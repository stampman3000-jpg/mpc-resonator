#include "mpc_vst2_abi.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <vector>

namespace {

constexpr int frames = 256;
constexpr int noteOffset = 37;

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

int indexOf(AEffect* effect, const char* name)
{
    for (int i = 0; i < effect->numParams; ++i) {
        char label[64] {};
        effect->dispatcher(effect, effGetParamName, i, 0, label, 0);
        if (std::strcmp(label, name) == 0)
            return i;
    }
    require(false, name);
    return -1;
}

void roundTrip(AEffect* effect)
{
    for (int i = 0; i < effect->numParams; ++i)
        effect->setParameter(effect, i, .18f + .018f * i);
    void* state = nullptr;
    const auto bytes = effect->dispatcher(effect, effGetChunk, 0, 0, &state, 0);
    require(bytes > 12 && state, "plugin exports a state chunk");
    auto* start = static_cast<const char*>(state);
    const std::vector<char> copy(start, start + bytes);
    std::vector<float> expected;
    for (int i = 0; i < effect->numParams; ++i) {
        expected.push_back(effect->getParameter(effect, i));
        effect->setParameter(effect, i, .97f);
    }
    require(effect->dispatcher(effect, effSetChunk, 0, bytes, const_cast<char*>(copy.data()), 0) == 1,
            "plugin restores its state chunk");
    for (int i = 0; i < effect->numParams; ++i)
        require(effect->getParameter(effect, i) == expected[i], "exact normalized chunk round-trip");
}

void legacyHead(AEffect* effect)
{
    const int head = indexOf(effect, "Head");
    require(head == effect->numParams - 1, "head appended after existing parameter indices");
    effect->setParameter(effect, head, 1.0f);
    void* state = nullptr;
    const auto bytes = effect->dispatcher(effect, effGetChunk, 0, 0, &state, 0);
    const auto* start = static_cast<const unsigned char*>(state);
    require(bytes > 12 && start, "state available for legacy check");
    std::vector<unsigned char> old(start, start + bytes);
    std::size_t headEntry = 12;
    for (int i = 0; i < head; ++i)
        headEntry += 1 + old.at(headEntry) + 8;
    const int headLength = old.at(headEntry);
    require(headLength == 4 && std::memcmp(old.data() + headEntry + 1, "head", 4) == 0, "legacy chunk head entry");
    old.erase(old.begin() + headEntry, old.begin() + headEntry + 1 + headLength + 8);
    --old[8];
    require(effect->dispatcher(effect, effSetChunk, 0, old.size(), old.data(), 0) == 1, "loads 0.1 state");
    require(effect->getParameter(effect, head) == 0.f, "legacy state defaults to the Open head");
}

void check(const char* library, bool insert)
{
    void* module = dlopen(library, RTLD_NOW | RTLD_LOCAL);
    if (!module) {
        std::fprintf(stderr, "%s\n", dlerror());
        std::exit(1);
    }
    auto entry = reinterpret_cast<AEffect* (*)(audioMasterCallback)>(dlsym(module, "VSTPluginMain"));
    require(entry != nullptr, "VSTPluginMain export");
    AEffect* effect = entry(host);
    require(effect && effect->magic == kEffectMagic, "valid effect instance");
    require(effect->numOutputs == 2 && effect->numInputs == (insert ? 2 : 0), "expected stereo I/O");
    require(effect->numPrograms == (insert ? 4 : 20), "factory program count");
    require(bool(effect->flags & effFlagsIsSynth) == !insert, "instrument/effect flags");
    char capability[] = "receiveVstMidiEvent";
    require(effect->dispatcher(effect, effCanDo, 0, 0, capability, 0) == 1, "accepts MIDI");
    open(effect);

    std::array<float, frames> left {}, right {};
    float* channels[] = {left.data(), right.data()};
    if (insert) {
        effect->setParameter(effect, indexOf(effect, "Mix"), 1);
        effect->setParameter(effect, indexOf(effect, "FX Tuning"), 1);
        open(effect);
        note(effect, 69, 0);
        left[noteOffset] = .85f;
        right[noteOffset] = -.60f;
    } else {
        note(effect, 69, noteOffset);
    }
    effect->processReplacing(effect, insert ? channels : nullptr, channels, frames);
    require(std::all_of(left.begin(), left.begin() + noteOffset, [](float x) { return x == 0; }),
            "sample-accurate note or in-place input onset");
    float energy = 0.0f;
    for (int i = noteOffset + 1; i < frames; ++i) {
        require(std::isfinite(left[i]) && std::isfinite(right[i]), "finite stereo output");
        energy += left[i] * left[i] + right[i] * right[i];
    }
    require(energy > 1e-8f, "audible resonator tail");
    roundTrip(effect);
    legacyHead(effect);
    effect->dispatcher(effect, effMainsChanged, 0, 0, nullptr, 0);
    effect->dispatcher(effect, effClose, 0, 0, nullptr, 0);
    dlclose(module);
    std::printf("PASS: %s ABI, MIDI timing, signal and state\n", insert ? "insert" : "instrument");
}

} // namespace

int main(int argc, char** argv)
{
    require(argc == 3, "usage: test_plugin instrument-library insert-library");
    check(argv[1], false);
    check(argv[2], true);
}
