#include "Engine.h"
#include "Presets.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <vector>

using namespace resonator;

namespace {

void require(bool result, const char* message)
{
    if (!result) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}

float peak(const std::vector<float>& audio)
{
    float result = 0.0f;
    for (float sample : audio) {
        require(std::isfinite(sample), "finite sample");
        result = std::max(result, std::fabs(sample));
    }
    return result;
}

void stableAtExtremes()
{
    Engine synth, fx(true);
    constexpr int frames = 1800;
    std::vector<float> left(frames), right(frames), input(frames);
    for (int i = 0; i < frames; ++i)
        input[i] = (i % 27 == 0) ? .99f : (i % 3 == 0 ? -.9f : .7f);
    input[88] = std::numeric_limits<float>::quiet_NaN();
    input[101] = std::numeric_limits<float>::infinity();

    for (auto rate : {44100, 48000}) {
        synth.prepare(rate);
        fx.prepare(rate);
        for (int body = Bar; body <= String; ++body) {
            for (int source = Mallet; source <= Bow; ++source) {
                for (float target : {float(Strike), float(Modes)}) {
                    auto params = defaultParameters();
                    for (std::size_t i = 0; i < params.size(); ++i)
                        params[i] = parameterInfo[i].max;
                    params[Body] = static_cast<float>(body);
                    params[Exciter] = static_cast<float>(source);
                    params[Head] = static_cast<float>(source);
                    params[FmTarget] = target;
                    params[Tone] = std::numeric_limits<float>::quiet_NaN();
                    synth.setParameters(params);
                    synth.reset();
                    for (int note : {0, 24, 36, 54, 66, 90, 110, 127})
                        synth.noteOn(0, note, 127);
                    synth.render(left.data(), right.data(), frames);
                    require(peak(left) <= 1.00001f && peak(right) <= 1.00001f, "bounded maxed instrument");
                    params[Size] = -12.0f;
                    params[Position] = 0.0f;
                    params[Decay] = 45.0f;
                    params[Damping] = 0.0f;
                    params[Hardness] = 0.0f;
                    synth.setParameters(params);
                    synth.render(left.data(), right.data(), frames);
                    require(peak(left) <= 1.00001f, "bounded changes on running voices");
                }
            }
            auto params = defaultParameters();
            params[Body] = static_cast<float>(body);
            params[FmAmount] = params[Mix] = params[Drive] = params[Level] = 100;
            params[FmRatio] = 8;
            params[Decay] = 6500;
            fx.setParameters(params);
            fx.reset();
            fx.render(left.data(), right.data(), frames, input.data(), input.data());
            require(peak(left) <= 1.00001f && peak(right) <= 1.00001f, "bounded wet insert");
        }
    }
}

// Hann-windowed local frequency search keeps a weak neighbouring partial from
// moving the estimate. A separate octave probe guards against reading silence.
double magnitude(const std::vector<float>& audio, double rate, double frequency)
{
    constexpr double tau = 6.283185307179586;
    const double step = tau * frequency / rate;
    const double sine = std::sin(step);
    const double cosine = std::cos(step);
    double imag = 0.0, real = 1.0, sumImag = 0.0, sumReal = 0.0;
    for (std::size_t i = 0; i < audio.size(); ++i) {
        const double sample = audio[i] * (.5 - .5 * std::cos(tau * i / audio.size()));
        sumImag += sample * imag;
        sumReal += sample * real;
        const double next = real * cosine - imag * sine;
        imag = imag * cosine + real * sine;
        real = next;
    }
    return std::hypot(sumImag, sumReal);
}

void requireTuned(const std::vector<float>& audio, int rate, float note)
{
    const double expected = noteToHz(note);
    const double middle = magnitude(audio, rate, expected);
    require(middle > .01, "audible root");
    require(middle > magnitude(audio, rate, expected * 1.05), "pitch rejects an adjacent frequency");
    double best = middle;
    int cents = 0;
    for (int offset = -12; offset <= 12; ++offset) {
        const double power = magnitude(audio, rate, expected * std::exp2(offset / 1200.0));
        if (power > best) {
            best = power;
            cents = offset;
        }
    }
    require(std::abs(cents) <= 3, "root within 3 cents at rendered pitch");
}

void tuning()
{
    Engine synth;
    for (int rate : {44100, 48000}) {
        std::vector<float> audio(rate / 3);
        synth.prepare(rate);
        for (int body = Bar; body <= String; ++body) {
            auto params = defaultParameters();
            params[Body] = static_cast<float>(body);
            params[Exciter] = Pluck;
            params[FmAmount] = 0;
            params[Position] = 0;
            params[Damping] = 92;
            params[Decay] = 800;
            params[Size] = body & 1 ? 7.5f : 0.0f;
            synth.setParameters(params);
            synth.reset();
            synth.noteOn(0, 69, 110);
            synth.render(nullptr, nullptr, rate / 12);
            synth.render(audio.data(), nullptr, static_cast<int>(audio.size()));
            requireTuned(audio, rate, 69 - params[Size]);
        }
    }
}

void insertTuningAndDry()
{
    Engine fx(true);
    auto params = defaultParameters();
    params[Body] = Tube;
    params[Root] = 60;
    params[Inharmonicity] = params[FmAmount] = params[Drive] = 0;
    params[Mix] = 100;
    params[Follow] = 1;
    fx.setParameters(params);
    fx.prepare(48000);
    std::vector<float> source(10000), left(source.size()), right(source.size());

    auto verify = [&](int note) {
        fx.allNotesOff(15, true); // Clear the ring while preserving the held notes on channels 0 and 1.
        source.assign(source.size(), 0.0f);
        source[0] = 1.0f;
        left = source;
        fx.render(left.data(), right.data(), static_cast<int>(left.size()), left.data(), nullptr);
        requireTuned(left, 48000, static_cast<float>(note));
        require(peak(right) > 0.00001f, "insert has stereo pickup");
    };

    verify(60);
    fx.noteOn(0, 67, 127);
    fx.noteOn(1, 76, 120);
    verify(76);
    fx.noteOff(1, 76);
    verify(67);
    fx.noteOff(0, 67);
    verify(60);
    params[Follow] = 0;
    fx.setParameters(params);
    fx.noteOn(0, 75, 127);
    verify(60);

    params[Mix] = 0;
    params[Level] = 0;
    fx.setParameters(params);
    fx.reset();
    for (std::size_t i = 0; i < source.size(); ++i)
        source[i] = (i % 19 - 9.0f) / 10.0f;
    fx.render(left.data(), right.data(), static_cast<int>(left.size()), source.data(), source.data());
    require(source == left && source == right, "exact dry path at zero mix");
}

void modulationAndVelocity()
{
    Engine synth;
    constexpr int sampleRate = 48000;
    std::vector<float> audio(9600);
    auto params = defaultParameters();
    params[Body] = Tube;
    params[Exciter] = Pluck;
    params[Inharmonicity] = params[Drive] = params[Spread] = 0;
    params[Decay] = 2100;
    params[Tone] = 100;
    params[FmTarget] = Modes;
    params[FmRatio] = .5f;
    params[FmAmount] = 0;
    auto sound = [&](int velocity, int note) {
        synth.setParameters(params);
        synth.reset();
        synth.noteOn(0, note, velocity);
        synth.render(nullptr, nullptr, 1200);
        synth.render(audio.data(), nullptr, static_cast<int>(audio.size()));
    };
    sound(110, 69);
    const double drySideband = magnitude(audio, sampleRate, 1100);
    const double dryRoot = magnitude(audio, sampleRate, 440);
    params[FmAmount] = 100;
    sound(110, 69);
    require(magnitude(audio, sampleRate, 1100) > 4.0 * drySideband + .01, "modes target produces an FM sideband");
    require(magnitude(audio, sampleRate, 440) > .9 * dryRoot, "mode FM retains the pitch anchor");

    params[Body] = String;
    params[Exciter] = Mallet;
    params[FmAmount] = 0;
    params[Position] = 8;
    params[Stiffness] = 36;
    params[Hardness] = 55;
    params[Velocity] = 100;
    sound(28, 57);
    const double felt = magnitude(audio, sampleRate, 1100) / magnitude(audio, sampleRate, 220);
    sound(122, 57);
    const double hard = magnitude(audio, sampleRate, 1100) / magnitude(audio, sampleRate, 220);
    require(hard > 1.25 * felt, "velocity increases upper partials as well as amplitude");
}

void membraneHeads()
{
    constexpr int rate = 48000;
    Engine synth;
    auto params = defaultParameters();
    params[Body] = Membrane;
    params[Decay] = 510;
    params[Material] = 61;
    params[Position] = 9;
    params[Damping] = 29;
    params[Inharmonicity] = 31;
    params[Stiffness] = 95;
    params[FmAmount] = params[Drive] = 0;

    std::array<std::vector<float>, HeadCount> heads;
    for (int i = 0; i < HeadCount; ++i) {
        params[Head] = static_cast<float>(i);
        heads[i].resize(10000);
        synth.setParameters(params);
        synth.reset();
        synth.noteOn(0, 48, 116);
        synth.render(heads[i].data(), nullptr, static_cast<int>(heads[i].size()));
        require(peak(heads[i]) > .08f, "each membrane shape has an audible strike");
    }
    auto tail = [](const std::vector<float>& audio) {
        double energy = 0;
        for (auto i = audio.begin() + 6000; i != audio.end(); ++i)
            energy += *i * *i;
        return energy;
    };
    const float tonic = noteToHz(48);
    require(tail(heads[DryHead]) < .02 * tail(heads[OpenHead]), "dry head has a shorter ring than the open head");
    require(tail(heads[TwinHead]) < .8 * tail(heads[OpenHead]), "twin head settles faster than the open head");
    require(magnitude(heads[KettleHead], rate, 1.5 * tonic) > 2 * magnitude(heads[OpenHead], rate, 1.5 * tonic),
            "kettle emphasises the 3:2 mode");
}

void stealing()
{
    Engine synth;
    for (int i = 0; i < voiceCount; ++i)
        synth.noteOn(0, 60 + i, 100);
    require(synth.activeVoices() == voiceCount, "eight voices");
    synth.noteOff(0, 64);
    synth.noteOn(0, 80, 100);
    require(synth.noteHeld(0, 60) && synth.noteHeld(0, 80), "released note stolen before held notes");
    synth.noteOn(0, 81, 100);
    require(!synth.noteHeld(0, 60) && synth.noteHeld(0, 61), "oldest held is stolen when full");
    require(synth.activeVoices() == voiceCount, "voice limit under steals");
    synth.allNotesOff(0, true);
    require(synth.activeVoices() == 0, "all sound off purges bank");
    synth.noteOn(2, 60, 100);
    synth.noteOn(3, 60, 100);
    synth.noteOn(2, 60, 0);
    require(!synth.noteHeld(2, 60) && synth.noteHeld(3, 60), "zero-velocity note-off is channel-specific");
}

void tailsAndDenormals()
{
    Engine synth, fx(true);
    auto params = defaultParameters();
    params[Exciter] = Bow;
    params[Mix] = 100;
    params[Decay] = 45;
    params[Material] = 0;
    params[Tone] = 0;
    synth.setParameters(params);
    fx.setParameters(params);
    fx.reset();
    std::vector<float> buffer(256), tiny(256, std::numeric_limits<float>::denorm_min());
    synth.noteOn(0, 60, 110);
    for (int block = 0; block < 40; ++block)
        synth.render(buffer.data(), nullptr, static_cast<int>(buffer.size()));
    require(peak(buffer) > .0005f, "bow sustains beyond the short ring");
    synth.noteOff(0, 60);
    for (int block = 0; block < 900; ++block) {
        synth.render(buffer.data(), nullptr, static_cast<int>(buffer.size()));
        for (float value : buffer)
            require(std::fpclassify(value) != FP_SUBNORMAL, "normal or zero synth output");
    }
    require(peak(buffer) == 0.0f && synth.activeVoices() == 0, "tail falls to exact silence");
    fx.render(buffer.data(), nullptr, static_cast<int>(buffer.size()), tiny.data(), tiny.data());
    require(peak(buffer) == 0.0f, "subnormal FX input renders silence");
}

void deterministic()
{
    Engine synth;
    for (const auto& preset : instrumentPresets) {
        std::vector<float> once(4100), chunks(4100);
        synth.setParameters(preset.values);
        synth.reset();
        synth.noteOn(0, preset.auditionNote, 110);
        synth.render(once.data(), nullptr, static_cast<int>(once.size()));
        synth.reset();
        synth.noteOn(0, preset.auditionNote, 110);
        for (int i = 0; i < static_cast<int>(chunks.size()); i += 91)
            synth.render(chunks.data() + i, nullptr, std::min(91, static_cast<int>(chunks.size()) - i));
        require(peak(once) > .0001f, "factory preset produces audio");
        require(once == chunks, "reset and block boundaries preserve deterministic audio");
    }
}

} // namespace

int main()
{
    stableAtExtremes();
    tuning();
    insertTuningAndDry();
    modulationAndVelocity();
    membraneHeads();
    stealing();
    tailsAndDenormals();
    deterministic();
    std::cout << "PASS: extremes, pitch, FM sidebands, velocity, membrane heads, insert mix and tuning, steals, denormals, determinism\n";
}
