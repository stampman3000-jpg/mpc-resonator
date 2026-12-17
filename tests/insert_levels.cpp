#include "mpc_vst2_abi.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <dlfcn.h>
#include <vector>

namespace {
constexpr int sampleRate = 48000;
constexpr int blockSize = 240;
constexpr int frameCount = 4 * sampleRate;
constexpr double tau = 6.283185307179586;
constexpr int mixParameter = 13;
enum class Signal { Tone, Drums };
constexpr int changeInterval = sampleRate / 4;
struct Levels { double peak; double rms; };

void require(bool pass, const char* message)
{
    if (!pass) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{
    return op == audioMasterVersion ? 2400 : 0;
}

using Entry = AEffect* (*)(audioMasterCallback);
using Stereo = std::array<std::vector<float>, 2>;

Entry loadLibrary(const char* path)
{
    void* library = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!library) {
        std::fprintf(stderr, "%s\n", dlerror());
        std::exit(1);
    }
    auto entry = reinterpret_cast<Entry>(dlsym(library, "VSTPluginMain"));
    require(entry != nullptr, "find Resonator FX entry");
    return entry;
}

struct Instance {
    explicit Instance(Entry entry, int program) : effect(entry(host))
    {
        require(effect && effect->uniqueID == 0x52736e46 && effect->numParams == 17 &&
                effect->numPrograms == 4 && effect->numInputs == 2 && effect->numOutputs == 2,
                "Resonator FX VST metadata");
        effect->dispatcher(effect, effOpen, 0, 0, nullptr, 0);
        if (program >= 0)
            effect->dispatcher(effect, effSetProgram, 0, program, nullptr, 0);
    }

    ~Instance() { effect->dispatcher(effect, effClose, 0, 0, nullptr, 0); }

    Instance(const Instance&) = delete;
    Instance& operator=(const Instance&) = delete;

    AEffect* effect;
};

Stereo makeInput(Signal signal)
{
    Stereo stereo {std::vector<float>(frameCount), std::vector<float>(frameCount)};
    std::uint32_t random = 1;
    for (int i = 0; i < frameCount; ++i) {
        const double t = static_cast<double>(i) / sampleRate;
        if (signal == Signal::Tone) {
            const auto ramp = std::min(1.0, t / 0.02);
            stereo[0][i] = stereo[1][i] = 0.177828 * ramp * std::sin(tau * 130.813 * t);
            continue;
        }
        random = random * 1664525u + 1013904223u;
        const double noise = random / 2147483648.0 - 1;
        const auto kickTime = std::fmod(t, 1.0);
        const auto snareTime = std::fmod(t + 0.5, 1.0);
        const auto hatTime = std::fmod(t, 0.25);
        const auto kick = 0.51 * std::exp(-kickTime * 20) *
            std::sin(tau * (51 * kickTime + 3 * (1 - std::exp(-kickTime * 18))));
        const auto snare = 0.31 * std::exp(-snareTime * 31) *
            (0.77 * noise + 0.23 * std::sin(tau * 187 * snareTime));
        const auto hat = 0.08 * std::exp(-hatTime * 95) * noise * std::sin(tau * 7470 * t);
        const auto fadeIn = std::min(1.0, t / 0.001);
        stereo[0][i] = fadeIn * (kick + snare + hat);
        stereo[1][i] = fadeIn * (kick + snare - 0.7 * hat);
    }
    return stereo;
}

void changeSettings(AEffect* fx, int change)
{
    const int program = (change / 4) % 4;
    switch (change % 4) {
    case 0: fx->dispatcher(fx, effSetProgram, 0, program, nullptr, 0); break;
    case 1: fx->setParameter(fx, mixParameter, 0); break;
    case 2:
        fx->setParameter(fx, mixParameter, 1);
        fx->setParameter(fx, 2, 1);  // Decay
        fx->setParameter(fx, 4, 0);  // Damping
        fx->setParameter(fx, 12, 1); // Drive
        break;
    case 3:
        fx->setParameter(fx, 1, 1); // Body
        fx->setParameter(fx, 9, 1); // FM Amount
        break;
    }
}

Stereo render(Entry entry, const Stereo& input, int program, float mix, bool automate = false)
{
    Instance instance(entry, program);
    auto* fx = instance.effect;
    if (mix >= 0)
        fx->setParameter(fx, mixParameter, mix);
    fx->dispatcher(fx, effSetSampleRate, 0, 0, nullptr, sampleRate);
    fx->dispatcher(fx, effSetBlockSize, 0, blockSize, nullptr, 0);
    fx->dispatcher(fx, effMainsChanged, 0, 1, nullptr, 0);
    Stereo output = input; // Use the MPC's in-place insert buffers.
    for (int frame = 0; frame < frameCount; frame += blockSize) {
        if (automate && frame % changeInterval == 0)
            changeSettings(fx, frame / changeInterval);
        float* channels[] = {output[0].data() + frame, output[1].data() + frame};
        fx->processReplacing(fx, channels, channels, blockSize);
    }
    fx->dispatcher(fx, effMainsChanged, 0, 0, nullptr, 0);
    return output;
}

Levels measure(const Stereo& signal, int first = 0, int end = frameCount)
{
    double peak = 0, sum = 0;
    for (const auto& channel : signal) {
        for (int i = first; i < end; ++i) {
            const double sample = channel[i];
            require(std::isfinite(sample), "finite audio");
            peak = std::max(peak, std::abs(sample));
            sum += sample * sample;
        }
    }
    return {20 * std::log10(peak), 10 * std::log10(sum / (2 * (end - first)))};
}

void testAutomation(Entry entry)
{
    const Stereo silence {std::vector<float>(frameCount), std::vector<float>(frameCount)};
    require(render(entry, silence, -1, 1, true) == silence, "silence survives automation and program changes");
    const auto tone = makeInput(Signal::Tone);
    const auto steady = render(entry, tone, -1, -1);
    const auto a = measure(steady, 3 * sampleRate, 7 * sampleRate / 2);
    const auto b = measure(steady, 7 * sampleRate / 2, 4 * sampleRate);
    require(std::abs(a.rms - b.rms) < 0.3, "steady tone makeup settles without gain oscillation");

    const auto switched = render(entry, tone, -1, -1, true);
    require(measure(switched).peak <= 0.0001, "extreme Mix, resonance, drive and programs stay within full scale");
    double edge = 0;
    for (const auto& channel : switched) {
        for (int frame = changeInterval; frame < frameCount; frame += changeInterval)
            edge = std::max(edge, static_cast<double>(std::abs(channel[frame] - channel[frame - 1])));
    }
    std::printf("Automation: largest boundary jump %.4f FS, settled RMS variation %.3f dB\n",
                edge, std::abs(a.rms - b.rms));
    require(edge < 0.08, "parameter and program changes avoid abrupt output steps on a sustained tone");
}

std::vector<unsigned char> saveChunk(AEffect* effect)
{
    void* chunk = nullptr;
    const auto size = effect->dispatcher(effect, effGetChunk, 0, 0, &chunk, 0);
    require(chunk && size > 12, "FX state is available");
    const auto* bytes = static_cast<const unsigned char*>(chunk);
    return {bytes, bytes + size};
}

void compareSavedStates(Entry current, Entry previous)
{
    for (int program = 0; program < 4; ++program) {
        Instance old(previous, program), now(current, -1);
        old.effect->setParameter(old.effect, 0, .3125f);
        old.effect->setParameter(old.effect, mixParameter, .6875f);
        auto chunk = saveChunk(old.effect);
        const auto loaded = now.effect->dispatcher(now.effect, effSetChunk, 0, chunk.size(), chunk.data(), 0);
        require(loaded == 1 && saveChunk(now.effect) == chunk, "old FX project state round-trips byte for byte");
    }
}
} // namespace

int main(int argc, char** argv)
{
    require(argc == 2 || argc == 3, "expected Resonator FX VST and optional previous VST");
    auto entry = loadLibrary(argv[1]);
    if (argc == 3)
        compareSavedStates(entry, loadLibrary(argv[2]));
    testAutomation(entry);
    constexpr std::array names {"Default", "Tuned Bronze", "Pipe Doubler", "Sheet Wash", "Drum Skin"};
    for (auto signal : {Signal::Tone, Signal::Drums}) {
        const auto input = makeInput(signal);
        const auto dry = measure(input);
        std::printf("%s input peak/RMS %6.2f/%6.2f dBFS\n", signal == Signal::Tone ? "Tone" : "Drums", dry.peak, dry.rms);
        for (int i = 0; i < static_cast<int>(names.size()); ++i) {
            require(render(entry, input, i - 1, 0) == input, "0% mix is exact dry pass-through");
            const auto mixed = measure(render(entry, input, i - 1, -1));
            const auto wet = measure(render(entry, input, i - 1, 1));
            std::printf("%-13s wet %6.2f/%6.2f  mixed %6.2f/%6.2f  mixed delta %6.2f/%6.2f dB\n",
                        names[i], wet.peak, wet.rms, mixed.peak, mixed.rms,
                        mixed.peak - dry.peak, mixed.rms - dry.rms);
            require(std::abs(mixed.rms - dry.rms) <= 2.0, "default and factory mixes are within 2 dB RMS of input");
            require(mixed.peak <= 0.0 && wet.peak <= 0.0, "makeup does not clip the references");
        }
    }
}
