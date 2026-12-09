#include "Presets.h"
#include "mpc_plugin.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <filesystem>
#include <fstream>
#include <string_view>
#include <thread>
#include <vector>

namespace {

namespace fs = std::filesystem;
using PluginEntry = AEffect* (*)(audioMasterCallback);
using Chunk = std::vector<unsigned char>;
using StereoBlock = std::array<std::array<float, 256>, 2>;

constexpr int frames = 256;
constexpr int noteOffset = 37;
constexpr int factoryCount = 20;
constexpr std::array<std::string_view, 19> releasedIds {
    "level", "body", "exciter", "hardness", "stiffness", "velocity", "decay", "material",
    "damping", "inharmonic", "position", "size", "fm_target", "fm_ratio", "fm_amount",
    "spread", "tone", "drive", "head",
};

void require(bool result, const char* message)
{
    if (!result) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

VstIntPtr host(AEffect*, VstInt32 opcode, VstInt32, VstIntPtr, void*, float)
{
    return opcode == audioMasterVersion ? kVstVersion : 0;
}

void open(AEffect* effect)
{
    effect->dispatcher(effect, effOpen, 0, 0, nullptr, 0);
    effect->dispatcher(effect, effSetSampleRate, 0, 0, nullptr, 48000);
    effect->dispatcher(effect, effSetBlockSize, 0, frames, nullptr, 0);
    effect->dispatcher(effect, effMainsChanged, 0, 1, nullptr, 0);
}

void close(AEffect* effect)
{
    effect->dispatcher(effect, effMainsChanged, 0, 0, nullptr, 0);
    effect->dispatcher(effect, effClose, 0, 0, nullptr, 0);
}

void note(AEffect* effect, int key, int offset)
{
    VstMidiEvent event {};
    event.type = kVstMidiType;
    event.byteSize = sizeof(event);
    event.midiData[0] = static_cast<char>(0x90);
    event.midiData[1] = static_cast<char>(key);
    event.midiData[2] = static_cast<char>(117);
    event.deltaFrames = offset;
    VstEvents events {};
    events.numEvents = 1;
    events.events[0] = reinterpret_cast<VstEvent*>(&event);
    effect->dispatcher(effect, effProcessEvents, 0, 0, &events, 0);
}

StereoBlock renderHit(AEffect* effect)
{
    StereoBlock audio {};
    float* channels[] = {audio[0].data(), audio[1].data()};
    note(effect, 69, noteOffset);
    effect->processReplacing(effect, nullptr, channels, frames);
    return audio;
}

Chunk saveChunk(AEffect* effect)
{
    void* state = nullptr;
    const auto bytes = effect->dispatcher(effect, effGetChunk, 0, 0, &state, 0);
    require(bytes > 12 && state, "plugin exports a state chunk");
    const auto* start = static_cast<const unsigned char*>(state);
    return {start, start + bytes};
}

bool loadChunk(AEffect* effect, Chunk& chunk)
{
    return effect->dispatcher(effect, effSetChunk, 0, chunk.size(), chunk.data(), 0) == 1;
}

std::string programName(AEffect* effect, int index)
{
    char name[kVstMaxProgNameLen + 1] {};
    require(effect->dispatcher(effect, effGetProgramNameIndexed, index, 0, name, 0) == 1,
            "indexed program name available");
    return name;
}

void selectProgram(AEffect* effect, int index)
{
    effect->dispatcher(effect, effSetProgram, 0, index, nullptr, 0);
}

void parameterContract(AEffect* effect)
{
    require(effect->uniqueID == 0x52736e31, "1.0.0 UID Rsn1");
    require(effect->numParams == static_cast<int>(releasedIds.size()), "1.0.0 parameter count");
    const auto chunk = saveChunk(effect);
    require(std::memcmp(chunk.data(), "MPCP\x02\0\0\0\x13\0\0\0", 12) == 0, "1.0.0 chunk header");
    std::size_t offset = 12;
    for (const auto id : releasedIds) {
        const auto length = chunk.at(offset++);
        require(offset + length + 8 <= chunk.size(), "complete parameter entry");
        const auto storedId = std::string_view(reinterpret_cast<const char*>(chunk.data() + offset), length);
        require(storedId == id, "1.0.0 parameter ID and host order");
        offset += length + 8;
    }
    std::puts("PASS: 1.0.0 UID, parameter count, IDs and order");
}

void factoryPrograms(AEffect* effect)
{
    using resonator::instrumentPresets;
    static_assert(std::size(instrumentPresets) == factoryCount);
    std::uint64_t digest = 14695981039346656037ULL;
    const auto addByte = [&digest](std::uint8_t byte) { digest = (digest ^ byte) * 1099511628211ULL; };
    for (int i = 0; i < factoryCount; ++i) {
        const auto& preset = instrumentPresets[i];
        require(programName(effect, i) == preset.name, "factory program name and index");
        selectProgram(effect, i);
        require(effect->dispatcher(effect, effGetProgram, 0, 0, nullptr, 0) == i, "factory program selects");
        for (const char* c = preset.name; *c; ++c)
            addByte(*c);
        addByte(0);
        addByte(preset.auditionNote);
        for (int p = 0; p < effect->numParams; ++p) {
            const float plain = preset.values[p];
            const float expected = mpc::detail::self(effect)->param(p).toNormalised(plain);
            require(effect->getParameter(effect, p) == expected, "factory program parameter");
            std::uint32_t bits;
            std::memcpy(&bits, &plain, sizeof(bits));
            for (int shift = 0; shift < 32; shift += 8)
                addByte(bits >> shift);
        }
    }
    // FNV-1a over names, audition notes and little-endian plain floats from the v1.0.0 tag.
    require(digest == 0xc804f25d1bdfb652ULL, "1.0.0 factory preset data");
    selectProgram(effect, 0);
}

void roundTrip(AEffect* effect)
{
    for (int i = 0; i < effect->numParams; ++i)
        effect->setParameter(effect, i, .18f + .018f * i);
    auto copy = saveChunk(effect);
    std::vector<float> expected;
    for (int i = 0; i < effect->numParams; ++i) {
        expected.push_back(effect->getParameter(effect, i));
        effect->setParameter(effect, i, .97f);
    }
    require(loadChunk(effect, copy), "plugin restores its state chunk");
    for (int i = 0; i < effect->numParams; ++i)
        require(effect->getParameter(effect, i) == expected[i], "exact normalized chunk round-trip");
}

void legacyHead(AEffect* effect)
{
    const int head = effect->numParams - 1;
    effect->setParameter(effect, head, 1.0f);
    auto old = saveChunk(effect);
    std::size_t headEntry = 12;
    for (int i = 0; i < head; ++i)
        headEntry += 1 + old.at(headEntry) + 8;
    const int headLength = old.at(headEntry);
    require(headLength == 4 && std::memcmp(old.data() + headEntry + 1, "head", 4) == 0, "legacy chunk head entry");
    old.erase(old.begin() + headEntry, old.begin() + headEntry + 1 + headLength + 8);
    --old[8];
    require(loadChunk(effect, old), "loads 0.1 state");
    require(effect->getParameter(effect, head) == 0.f, "legacy state defaults to the Open head");
}

void releasedChunk(PluginEntry entry, const fs::path& fixtures)
{
    // Saved by the released 1.0.0 ARMv7 binary after assigning these 19 normalized values.
    std::ifstream input(fixtures / "resonator-1.0.0-chunk.hex");
    Chunk old;
    for (unsigned byte; input >> std::hex >> byte;) {
        require(byte <= 255, "valid hex byte");
        old.push_back(static_cast<unsigned char>(byte));
    }
    require(input.eof() && old.size() == 315, "complete 1.0.0 chunk fixture");

    auto* loaded = entry(host);
    auto* reference = entry(host);
    require(loaded && reference, "fresh instances for historical chunk");
    open(loaded);
    open(reference);
    require(loadChunk(loaded, old), "loads 1.0.0 state");
    for (int i = 0; i < loaded->numParams; ++i) {
        const float expected = (i + 1) / 32.0f;
        require(loaded->getParameter(loaded, i) == expected, "1.0.0 normalized state exact");
        reference->setParameter(reference, i, expected);
    }
    // A fresh program using the saved settings and the restored state must render the same hit.
    reference->dispatcher(reference, effMainsChanged, 0, 1, nullptr, 0);
    const auto a = renderHit(loaded);
    const auto b = renderHit(reference);
    require(std::memcmp(a.data(), b.data(), sizeof(a)) == 0, "1.0.0 state renders identically");
    close(loaded);
    close(reference);
    std::puts("PASS: released 1.0.0 chunk restores every parameter and renders identically");
}

void bankPrograms(PluginEntry entry, const fs::path& fixtures, const fs::path& drive, const fs::path& folder)
{
    auto* before = entry(host);
    require(before && before->numPrograms == factoryCount, "no banks before copying fixtures");
    const auto persistent = drive / "MPC Documents/Resonator Banks";
    const auto content = folder / "Content/banks/Scrap_Kit/Soft_Hits";
    const auto local = folder / "banks";
    fs::create_directories(persistent);
    fs::create_directories(content);
    fs::create_directories(local);
    fs::copy_file(fixtures / "banks/tiny.json", persistent / "Tiny.json");
    fs::copy_file(fixtures / "banks/loose.json", content / "Loose_Name.JSON");
    fs::copy_file(fixtures / "banks/long-label.json", local / "Label.json");
    std::ofstream(local / "broken.json") << "{\"params\":{\"level\":1.,}}";
    std::ofstream(local / "other-plugin.json") << "{\"params\":{\"unrelated\":12}}";
    std::ofstream(local / "oversized.json") << "{}";
    fs::resize_file(local / "oversized.json", 2 * 1024 * 1024 + 1);
    require(before->numPrograms == factoryCount, "running instances keep their original program list");
    close(before);

    auto* effect = entry(host);
    require(effect && effect->numPrograms == factoryCount + 3, "fresh instance appends three valid expansion presets");
    factoryPrograms(effect);
    require(programName(effect, 20) == "Bell: Paper Bell", "persistent folder and named category");
    require(programName(effect, 21) == "Mis: 12345678901234567", "category abbreviation and UTF-8 truncation");
    require(programName(effect, 22) == "Soft Hits: Loose Name", "nested Content bank uses folder and filename");
    Chunk invalid {'M', 'P', 'C', 'P'};
    require(!loadChunk(effect, invalid), "invalid chunk rejected");
    selectProgram(effect, 20);
    const auto& plugin = *mpc::detail::self(effect);
    require(plugin.get(resonator::Level) == 35 && plugin.get(resonator::Head) == 3 &&
            plugin.get(resonator::Drive) == 0 && plugin.get(resonator::Spread) == 12,
            "preset overrides, range clamping and inherited base");
    require(std::abs(plugin.get(resonator::Decay) - 1234) < .01f, "bank uses plain units for logarithmic parameters");
    effect->setParameter(effect, resonator::Level, .4375f);
    auto saved = saveChunk(effect);
    selectProgram(effect, 0);
    require(effect->getParameter(effect, resonator::Level) != .4375f, "factory selection works after invalid chunk");
    require(loadChunk(effect, saved), "loads edited expansion state");
    selectProgram(effect, 1);
    require(effect->getParameter(effect, resonator::Level) == .4375f, "immediate effSetProgram preserves loaded chunk");
    std::this_thread::sleep_for(std::chrono::milliseconds(550));
    selectProgram(effect, 1);
    require(effect->dispatcher(effect, effGetProgram, 0, 0, nullptr, 0) == 1, "program selection resumes after 500 ms");
    close(effect);
    std::puts("PASS: factory presets, expansion locations and selection, malformed banks, and post-chunk guard");
}

void check(PluginEntry entry, const fs::path& fixtures)
{
    AEffect* effect = entry(host);
    require(effect && effect->magic == kEffectMagic, "valid effect instance");
    require(effect->numOutputs == 2 && effect->numInputs == 0, "expected instrument channels");
    require(effect->numPrograms == factoryCount, "factory program count");
    parameterContract(effect);
    require((effect->flags & effFlagsIsSynth) != 0, "instrument flag");
    char capability[] = "receiveVstMidiEvent";
    require(effect->dispatcher(effect, effCanDo, 0, 0, capability, 0) == 1, "accepts MIDI");
    open(effect);

    const auto [left, right] = renderHit(effect);
    require(std::all_of(left.begin(), left.begin() + noteOffset, [](float x) { return x == 0; }),
            "sample-accurate note onset");
    float energy = 0.0f;
    for (int i = noteOffset + 1; i < frames; ++i) {
        require(std::isfinite(left[i]) && std::isfinite(right[i]), "finite stereo output");
        energy += left[i] * left[i] + right[i] * right[i];
    }
    require(energy > 1e-8f, "audible resonator tail");
    roundTrip(effect);
    legacyHead(effect);
    close(effect);
    releasedChunk(entry, fixtures);
    std::puts("PASS: instrument ABI, MIDI timing, signal and state");
}

} // namespace

int main(int argc, char** argv)
{
    require(argc == 3, "usage: test_plugin instrument-library fixtures-directory");
    unsetenv("MPC_PLUGIN_FOLDER");
    auto temporary = (fs::temp_directory_path() / "resonator-test.XXXXXX").string();
    require(mkdtemp(temporary.data()) != nullptr, "temporary test drive");
    const fs::path drive = temporary;
    const auto folder = drive / "VST2 Plugins/Stampman3000 - VST - Resonator";
    fs::create_directories(folder / "VST");
    const auto library = folder / "VST" / fs::path(argv[1]).filename();
    fs::copy_file(argv[1], library);
    void* module = dlopen(library.c_str(), RTLD_NOW | RTLD_LOCAL);
    require(module, module ? "" : dlerror());
    const auto entry = reinterpret_cast<PluginEntry>(dlsym(module, "VSTPluginMain"));
    require(entry != nullptr, "VSTPluginMain export");
    check(entry, argv[2]);
    bankPrograms(entry, argv[2], drive, folder);
    dlclose(module);
    fs::remove_all(drive);
}
