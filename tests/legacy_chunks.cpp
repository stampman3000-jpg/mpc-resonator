// Arguments: current VST, optional 1.1.1 reference VST ("-" to skip), then Factory XPL chunks in order.
#include "Presets.h"
#include "mpc_vst2_abi.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <dlfcn.h>
#include <fstream>
#include <iterator>
#include <vector>

namespace {

using Entry = AEffect* (*)(audioMasterCallback);
using Chunk = std::vector<unsigned char>;
using Audio = std::vector<float>;
using resonator::instrumentPresets;
constexpr int sampleRate = 48000;
constexpr int blockSize = 240;
constexpr double regressionDb = 1.0;
constexpr double boostDb = 3.0;
constexpr double kneeDb = -2.5;
constexpr double ceilingDb = -1.0;

void require(bool ok, const char* message)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{
    return op == audioMasterVersion ? 2400 : 0;
}

Entry loadLibrary(const char* path)
{
    void* library = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!library) {
        std::fprintf(stderr, "dlopen(%s): %s\n", path, dlerror());
        std::exit(1);
    }
    auto entry = reinterpret_cast<Entry>(dlsym(library, "VSTPluginMain"));
    require(entry != nullptr, "VST entry point");
    return entry;
}

struct Instance {
    explicit Instance(Entry entry) : effect(entry(host))
    {
        require(effect && effect->uniqueID == 0x52736e31 && effect->numParams == 19 &&
                effect->numInputs == 0 && effect->numOutputs == 2, "Resonator VST metadata");
        effect->dispatcher(effect, effOpen, 0, 0, nullptr, 0);
        effect->dispatcher(effect, effSetSampleRate, 0, 0, nullptr, sampleRate);
        effect->dispatcher(effect, effSetBlockSize, 0, blockSize, nullptr, 0);
        effect->dispatcher(effect, effMainsChanged, 0, 1, nullptr, 0);
        // Play the SDK-documented editorless MPC prepare nudge before starting audio.
        const float level = effect->getParameter(effect, 0);
        effect->setParameter(effect, 0, level == 1.0f ? 0.0f : 1.0f);
        effect->setParameter(effect, 0, level);
        effect->dispatcher(effect, effStartProcess, 0, 0, nullptr, 0);
    }

    ~Instance()
    {
        effect->dispatcher(effect, effStopProcess, 0, 0, nullptr, 0);
        effect->dispatcher(effect, effMainsChanged, 0, 0, nullptr, 0);
        effect->dispatcher(effect, effClose, 0, 0, nullptr, 0);
    }

    Instance(const Instance&) = delete;
    Instance& operator=(const Instance&) = delete;

    AEffect* effect;
};

Chunk saveChunk(AEffect* fx)
{
    void* ptr = nullptr;
    auto size = fx->dispatcher(fx, effGetChunk, 0, 0, &ptr, 0);
    require(size > 12 && ptr, "saved state is available");
    const auto* bytes = static_cast<const unsigned char*>(ptr);
    return {bytes, bytes + size};
}

void loadChunk(AEffect* fx, Chunk& chunk)
{
    require(fx->dispatcher(fx, effSetChunk, 0, chunk.size(), chunk.data(), 0) == 1,
            "VST accepts the state chunk");
}

void selectProgram(AEffect* fx, int program)
{
    fx->dispatcher(fx, effSetProgram, 0, program, nullptr, 0);
}

void sendNote(AEffect* fx, int note, int velocity)
{
    VstMidiEvent event {};
    event.type = kVstMidiType;
    event.byteSize = sizeof(event);
    event.midiData[0] = static_cast<char>(velocity ? 0x90 : 0x80);
    event.midiData[1] = static_cast<char>(note);
    event.midiData[2] = static_cast<char>(velocity);
    VstEvents events {};
    events.numEvents = 1;
    events.events[0] = reinterpret_cast<VstEvent*>(&event);
    fx->dispatcher(fx, effProcessEvents, 0, 0, &events, 0);
}

Audio render(AEffect* fx, int note)
{
    // Two hits a second apart, at velocities 117 and 85, with a half-second release after each.
    Audio audio(2 * 2 * sampleRate);
    auto right = audio.data() + 2 * sampleRate;
    for (int frame = 0; frame < 2 * sampleRate; frame += blockSize) {
        if (frame % (sampleRate / 2) == 0)
            sendNote(fx, note, frame % sampleRate ? 0 : (frame == 0 ? 117 : 85));
        float* outputs[] = {audio.data() + frame, right + frame};
        fx->processReplacing(fx, nullptr, outputs, blockSize);
    }
    return audio;
}

struct Levels {
    double peak;
    double rms;
};

// Stereo peak and RMS from v1.1.1 (4901f35), rendered with the note sequence above.
constexpr Levels freshReference {-7.699, -23.053};
constexpr std::array<Levels, std::size(instrumentPresets)> factoryReference {{
    {-7.699, -23.053},   // Glass Bloom
    {-3.675, -26.755},   // Thumb Tines
    {-1.836, -25.145},   // Steel Pan
    {-3.285, -19.185},   // Bronze Courtyard
    {-6.688, -24.553},   // Hollow Chimes
    {-4.528, -19.307},   // Black Sheet
    {-10.080, -36.141},  // Alloy Rim
    {-4.835, -19.335},   // Ice Filament
    {-11.028, -35.002},  // Marimba Felt
    {-4.574, -21.414},   // Frosted Glass
    {-5.770, -31.652},   // Carbon Block
    {-1.121, -16.782},   // Bent Gong
    {-3.365, -25.497},   // Kick Shell
    {-1.291, -20.170},   // Wire Lattice
    {-9.092, -23.240},   // Air Column
    {-4.655, -29.954},   // Rain on Foil
    {-0.787, -17.779},   // Relay Clank
    {-11.217, -23.408},  // Low Lantern
    {-9.765, -34.429},   // Hard Rubber
    {-8.429, -21.994},   // Tension Cloud
}};

Levels measure(const Audio& audio)
{
    double peak = 0, sum = 0;
    for (double sample : audio) {
        require(std::isfinite(sample), "rendered sample is finite");
        peak = std::max(peak, std::abs(sample));
        sum += sample * sample;
    }
    require(peak > 0, "instrument render is audible");
    return {20 * std::log10(peak), 10 * std::log10(sum / audio.size())};
}

void compareLevels(const char* name, Levels current, Levels reference, double tolerance)
{
    std::printf("%-20s %8.3f %8.3f %8.3f %8.3f\n", name,
                reference.peak, reference.rms, current.peak, current.rms);
    require(current.peak <= ceilingDb + 0.001, "stereo peak stays within the limiter ceiling");
    const double boostedPeak = reference.peak + boostDb;
    if (boostedPeak <= kneeDb) {
        require(std::abs(current.peak - boostedPeak) <= tolerance, "unlimited peak lifts by 3 dB");
    } else {
        require(current.peak >= kneeDb - 0.01 && current.peak <= boostedPeak + 0.01,
                "loud peak falls between the knee and its uncompressed level");
    }
    // A short, hot patch can hit the ceiling on enough of its loudest samples
    // to lose some RMS while still getting the full boost below the knee.
    const double rmsTolerance = boostedPeak <= kneeDb ? tolerance : regressionDb;
    require(std::abs(current.rms - reference.rms - boostDb) <= rmsTolerance, "rendered RMS lifts towards 3 dB");
}

void compareWaveforms(const Audio& reference, const Audio& current)
{
    const double gain = std::pow(10.0, boostDb / 20.0);
    const double knee = std::pow(10.0, kneeDb / 20.0);
    const std::size_t frames = reference.size() / 2;
    double signal = 0, linearError = 0, totalError = 0;
    std::size_t limited = 0;
    for (std::size_t i = 0; i < frames; ++i) {
        const double left = reference[i] * gain, right = reference[i + frames] * gain;
        const double actualLeft = current[i], actualRight = current[i + frames];
        const double leftError = left - actualLeft, rightError = right - actualRight;
        const double error = leftError * leftError + rightError * rightError;
        const double peak = std::max(std::abs(left), std::abs(right));
        signal += left * left + right * right;
        totalError += error;
        if (peak <= knee) {
            linearError += error;
        } else {
            ++limited;
            require(std::abs(actualLeft * right - actualRight * left) < 0.0005,
                    "limiter preserves the stereo balance");
        }
    }
    // Toolchains can round the original DSP differently. Allow -70 dB of error below the knee.
    require(linearError <= signal * 1e-7, "waveform below the knee is the original plus 3 dB");
    std::printf("  limiter frames %.3f%%, difference %.2f dB relative to +3 dB render\n",
                100.0 * limited / frames, 10 * std::log10(totalError / signal));
    require(limited <= frames / 20 && totalError <= signal * 0.04,
            "factory limiter only affects brief peaks");
}

void compareLegacyState(Entry current, AEffect* old, int program, int note)
{
    Instance restored(current);
    selectProgram(restored.effect, program);
    old->setParameter(old, 0, 0.314f);
    auto chunk = saveChunk(old);
    loadChunk(restored.effect, chunk);
    require(saveChunk(restored.effect) == chunk, "edited 1.1.1 chunk round-trips byte for byte");
    selectProgram(restored.effect, program);
    require(saveChunk(restored.effect) == chunk, "follow-up program selection preserves edited 1.1.1 state");
    loadChunk(old, chunk);
    const auto reference = render(old, note);
    const auto recall = render(restored.effect, note);
    compareWaveforms(reference, recall);
}

} // namespace

int main(int argc, char** argv)
{
    constexpr int count = std::size(instrumentPresets);
    require(argc == count + 3, "expected current VST, reference VST or '-', and 20 chunks");
    const auto current = loadLibrary(argv[1]);
    const auto legacy = argv[2][0] == '-' && argv[2][1] == '\0' ? nullptr : loadLibrary(argv[2]);

    std::puts("Patch                v1.1.1 peak/rms    current peak/rms  (dBFS)");
    {
        Instance now(current);
        const int note = instrumentPresets[0].auditionNote;
        const auto actual = measure(render(now.effect, note));
        if (legacy) {
            Instance old(legacy);
            compareLevels("Fresh instance", actual, measure(render(old.effect, note)), 0.5);
        } else {
            compareLevels("Fresh instance", actual, freshReference, regressionDb);
        }
    }

    for (int i = 0; i < count; ++i) {
        Instance now(current);
        std::ifstream stream(argv[i + 3], std::ios::binary);
        Chunk chunk((std::istreambuf_iterator<char>(stream)), {});
        require(!chunk.empty(), "Factory chunk was extracted from XPL");
        loadChunk(now.effect, chunk);
        selectProgram(now.effect, i);
        const auto& preset = instrumentPresets[i];
        const auto audio = render(now.effect, preset.auditionNote);
        const auto actual = measure(audio);
        if (legacy) {
            Instance old(legacy);
            require(old.effect->numPrograms == count, "1.1.1 factory program count");
            selectProgram(old.effect, i);
            require(saveChunk(old.effect) == saveChunk(now.effect), "XPL matches the 1.1.1 factory program state");
            const auto reference = render(old.effect, preset.auditionNote);
            compareLevels(preset.name, actual, measure(reference), 0.5);
            compareWaveforms(reference, audio);
            compareLegacyState(current, old.effect, i, preset.auditionNote);
        } else {
            compareLevels(preset.name, actual, factoryReference[i], regressionDb);
        }
    }
    std::puts("PASS: fresh and Factory XPL renders, plus edited 1.1.1 chunks when a reference VST is supplied");
}
