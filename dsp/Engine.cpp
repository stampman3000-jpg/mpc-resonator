#include "Engine.h"
#include "Models.h"

#include <algorithm>
#include <cmath>

#if defined(__SSE__)
#include <xmmintrin.h>
#endif

namespace resonator {
namespace {

constexpr float pi = 3.14159265358979323846f;
constexpr float tau = 2.0f * pi;
constexpr float silence = 1.0e-14f;

class FlushDenormals {
public:
    FlushDenormals()
    {
#if defined(__aarch64__)
        asm volatile("mrs %0, fpcr" : "=r"(previous_));
        const auto flush = previous_ | (1ULL << 24);
        asm volatile("msr fpcr, %0" :: "r"(flush));
#elif defined(__arm__) && defined(__VFP_FP__) && !defined(__SOFTFP__)
        asm volatile("vmrs %0, fpscr" : "=r"(previous_));
        const auto flush = previous_ | (1U << 24);
        asm volatile("vmsr fpscr, %0" :: "r"(flush));
#elif defined(__SSE__)
        previous_ = _mm_getcsr();
        _mm_setcsr(previous_ | 0x8040);
#endif
    }

    ~FlushDenormals()
    {
#if defined(__aarch64__)
        asm volatile("msr fpcr, %0" :: "r"(previous_));
#elif defined(__arm__) && defined(__VFP_FP__) && !defined(__SOFTFP__)
        asm volatile("vmsr fpscr, %0" :: "r"(previous_));
#elif defined(__SSE__)
        _mm_setcsr(previous_);
#endif
    }

private:
#if defined(__aarch64__)
    std::uint64_t previous_ = 0;
#elif defined(__arm__) || defined(__SSE__)
    std::uint32_t previous_ = 0;
#endif
};

float unit(float percent) { return percent * .01f; }
float lerp(float a, float b, float t) { return a + (b - a) * t; }
float loss(float seconds, float rate) { return std::exp(-1.0f / (seconds * rate)); }
// The oscillator and its phase offsets stay within one cycle of the table.
float wrap(float cycles)
{
    if (cycles < 0.0f)
        cycles += 1.0f;
    return cycles >= 1.0f ? cycles - 1.0f : cycles;
}

float quiet(float value) { return std::fabs(value) < 1.0e-29f ? 0.0f : value; }

float clip(float value)
{
    const float x = std::clamp(value, -3.0f, 3.0f);
    const float square = x * x;
    return x * (27.0f + square) / (27.0f + 9.0f * square);
}

bool validKey(int channel, int note)
{
    return channel >= 0 && channel < 16 && note >= 0 && note < 128;
}

float whiteNoise(std::uint32_t& seed)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return static_cast<float>(seed >> 8) * (1.0f / 8388608.0f) - 1.0f;
}

} // namespace

Engine::Engine(bool insert) : insert_(insert)
{
    for (int i = 0; i < sineSize; ++i)
        sineTable_[i] = std::sin(tau * static_cast<float>(i) / sineSize);
    prepare(rate_);
}

void Engine::prepare(double sampleRate)
{
    rate_ = static_cast<float>(std::isfinite(sampleRate)
                                   ? std::clamp(sampleRate, 8000.0, 192000.0)
                                   : 48000.0);
    smooth_ = 1.0f - loss(.005f, rate_);
    powerRate_ = 1.0f - loss(.4f, rate_);
    makeupRate_ = 1.0f - loss(.1f, rate_);
    hpRate_ = 1.0f - std::exp(-tau * 28.0f / rate_);
    fadeLoss_ = loss(.0015f, rate_);
    bowRelease_ = 1.0f - loss(.055f, rate_);
    tensionLoss_ = loss(.016f, rate_);
    pluckLoss_ = loss(.00018f, rate_);
    reset();
    updateSettings();
}

void Engine::reset()
{
    voices_ = {};
    insertBanks_ = {};
    heldKeys_.fill(0);
    eventCount_ = 0;
    followKey_ = -1;
    insertNote_ = -1;
    filter_ = {};
    inputLow_ = {};
    mix_ = unit(params_[Mix]);
    level_ = unit(params_[Level]);
    drive_ = unit(params_[Drive]);
    dryPower_ = mixPower_ = 0.0f;
    makeupTarget_ = makeupGain_ = 1.0f;
    makeupFrames_ = 0;
    if (insert_)
        tuneInsert();
}

void Engine::setParameters(const Parameters& values)
{
    if (values == params_)
        return;
    Parameters next;
    for (std::size_t i = 0; i < values.size(); ++i) {
        const auto& info = parameterInfo[i];
        float value = std::isfinite(values[i]) ? values[i] : info.initial;
        value = std::clamp(value, info.min, info.max);
        if (info.kind == ParamKind::Integer || info.kind == ParamKind::Choice)
            value = std::round(value);
        next[i] = value;
    }
    if (next == params_)
        return;

    const auto previous = params_;
    params_ = next;
    updateSettings();
    // Mix, level, tone and drive never require rebuilding poles.
    const bool rebuild = previous[Body] != next[Body] || previous[Decay] != next[Decay]
                      || previous[Material] != next[Material] || previous[Damping] != next[Damping]
                      || previous[Inharmonicity] != next[Inharmonicity] || previous[Position] != next[Position]
                      || previous[Size] != next[Size] || previous[Spread] != next[Spread]
                      || previous[FmRatio] != next[FmRatio] || previous[FmTarget] != next[FmTarget]
                      || (params_[Body] == Membrane && previous[Head] != next[Head]);
    if (insert_) {
        if (rebuild)
            insertNote_ = -1;
        tuneInsert();
        return;
    }
    const bool updateExciter = previous[Hardness] != next[Hardness] || previous[Stiffness] != next[Stiffness]
                            || previous[Velocity] != next[Velocity];
    for (Voice& voice : voices_) {
        if (voice.note < 0)
            continue;
        if (rebuild) {
            const int oldTail = voice.bank.tailFrames;
            configureBank(voice.bank, voice.note, (voice.started & 1) ? -.28f : .28f);
            voice.remaining = std::max(1, voice.remaining + voice.bank.tailFrames - oldTail);
        }
        if (updateExciter || rebuild)
            configureVoice(voice);
    }
}

void Engine::updateSettings()
{
    exciter_ = static_cast<int>(params_[Exciter]);
    fmDepth_ = unit(params_[FmAmount]);
    fmModes_ = insert_ || params_[FmTarget] == Modes;
    burstLoss_ = loss(lerp(.030f, .0035f, unit(params_[Stiffness])), rate_);
    fmLoss_ = loss(lerp(.034f, .006f, unit(params_[Stiffness])), rate_);
    const float cutoff = 160.0f * std::exp2(7.1f * unit(params_[Tone]));
    toneRate_ = params_[Tone] >= 99.9f ? 1.0f : 1.0f - std::exp(-tau * cutoff / rate_);
}

void Engine::configureBank(Bank& bank, int note, float pan)
{
    const int body = static_cast<int>(params_[Body]);
    const auto& modes = body == Membrane ? heads[static_cast<int>(params_[Head])] : bodies[body];
    const float root = noteToHz(static_cast<float>(note) - params_[Size]);
    const float stretch = unit(params_[Inharmonicity]);
    const float position = lerp(.04f, .92f, unit(params_[Position]));
    const float material = unit(params_[Material]);
    const float damping = unit(params_[Damping]);
    const float spread = unit(params_[Spread]);
    const float t60 = params_[Decay] * .001f * lerp(.62f, 1.38f, material);
    const float maxModHz = rate_ * (fmModes_ ? .045f : .14f);
    bank.modStep = std::min(root * params_[FmRatio], maxModHz) / rate_;
    float longest = 0.0f;
    bank.modes = 0;

    for (int i = 0; i < modeCount; ++i) {
        const Mode mode = modes[i];
        const float harmonic = static_cast<float>(i + 1);
        float ratio = mode.ratio;
        if (i > 0) {
            switch (body) {
            case Bar:       ratio = lerp(harmonic * harmonic, ratio, stretch); break;
            case Tube:      ratio += stretch * (harmonic - 1.0f); break;
            case String:    ratio *= std::sqrt(1.0f + .0028f * stretch * (harmonic * harmonic - 1.0f)); break;
            default:        ratio = 1.0f + (ratio - 1.0f) * lerp(.92f, 1.18f, stretch); break;
            }
        }

        const float normalized = ratio * root / rate_;
        const float aliasWeight = std::clamp((.46f - normalized) * 14.285714f, 0.0f, 1.0f);
        if (aliasWeight == 0.0f) {
            bank.real[i] = bank.imag[i] = 0.0f;
            bank.cosine[i] = bank.sine[i] = 0.0f;
            bank.left[i] = bank.right[i] = bank.inputGain[i] = 0.0f;
            continue;
        }

        const float height = std::sqrt(std::fabs(ratio - 1.0f));
        const float lossRate = (1.0f + height * lerp(.17f, 1.80f, damping) * lerp(1.24f, .61f, material))
                             / (t60 * mode.decay);
        longest = std::max(longest, 1.0f / lossRate);
        const float radius = std::exp(-6.907755f * lossRate / rate_);
        bank.cosine[i] = radius * std::cos(tau * normalized);
        bank.sine[i] = radius * std::sin(tau * normalized);
        const float lossPerSample = 1.0f - radius;
        // Moderate the gain of long modes on continuous audio while letting a
        // short impulse excite them strongly enough to hear the tail.
        bank.inputGain[i] = insert_ ? std::min(.045f, .055f * std::sqrt(lossPerSample) + 2.4f * lossPerSample) : 1.0f;

        float pickup = 1.0f;
        if (i > 0) {
            if (body == String || body == Tube)
                pickup = std::sin(pi * position * ratio);
            else
                pickup = .38f + .62f * std::cos(pi * position * (1.2f + .57f * harmonic));
        }
        float gain = mode.gain * aliasWeight * pickup / (1.0f + height * lerp(.43f, .06f, material));
        if (body == Tube && i % 2 != 0)
            gain *= lerp(1.0f, .40f, stretch);
        const float side = i == 0 ? 0.0f : ((i & 1) ? -.46f : .46f);
        const float balance = (pan + side) * spread;
        bank.left[i] = gain * (1.0f - balance);
        bank.right[i] = gain * (1.0f + balance);
        bank.modes = i + 1;
    }
    bank.tailFrames = static_cast<int>(rate_ * (1.75f * longest + .30f));
}

void Engine::configureVoice(Voice& voice)
{
    const float hardness = std::clamp(unit(params_[Hardness])
                          + (voice.velocity - .45f) * unit(params_[Velocity]), 0.0f, 1.0f);
    const float stiffness = unit(params_[Stiffness]);
    const float contact = lerp(.0029f, .00007f, stiffness) * lerp(1.65f, .42f, hardness);
    voice.contactLoss = loss(contact, rate_);
    voice.noiseRate = 1.0f - std::exp(-tau * lerp(165.0f, 14000.0f, hardness * hardness) / rate_);
    voice.bowRate = 1.0f - loss(lerp(.31f, .026f, stiffness), rate_);
    const float root = noteToHz(static_cast<float>(voice.note) - params_[Size]);
    voice.fmStep = std::min(root * lerp(1.35f, 4.8f, hardness), rate_ * .18f) / rate_;
}

Engine::Voice& Engine::pickVoice()
{
    Voice* best = &voices_.front();
    for (Voice& candidate : voices_) {
        if (candidate.note < 0)
            return candidate;
        if (candidate.held != best->held) {
            if (!candidate.held)
                best = &candidate;
        } else if (candidate.held ? candidate.started < best->started : candidate.energy < best->energy) {
            best = &candidate;
        }
    }
    return *best;
}

void Engine::noteOn(int channel, int note, int velocity)
{
    if (!validKey(channel, note))
        return;
    if (velocity <= 0) {
        noteOff(channel, note);
        return;
    }
    ++eventCount_;
    if (insert_) {
        followKey_ = channel * midiNotes + note;
        heldKeys_[followKey_] = eventCount_;
        tuneInsert();
        return;
    }

    // A repeat hit releases the earlier exciter but can leave its body ringing.
    noteOff(channel, note);
    Voice& voice = pickVoice();
    const Stereo previous = voice.last;
    voice = {};
    voice.fade = previous;
    voice.held = true;
    voice.note = note;
    voice.channel = channel;
    voice.started = eventCount_;
    voice.velocity = static_cast<float>(std::min(127, velocity)) / 127.0f;
    voice.level = voice.velocity * (.52f + .46f * voice.velocity);
    voice.random = (static_cast<std::uint32_t>(eventCount_) * 0x9e3779b9U) | 1U;
    voice.pulse = voice.burst = voice.fmEnvelope = 1.0f;
    configureBank(voice.bank, note, (eventCount_ & 1) ? -.28f : .28f);
    configureVoice(voice);
    if (params_[Body] == Membrane && params_[Head] == TwinHead && exciter_ != Bow)
        voice.tensionStep = .17f * voice.velocity * noteToHz(static_cast<float>(note) - params_[Size]) / rate_;
    voice.remaining = voice.bank.tailFrames;
}

void Engine::noteOff(int channel, int note)
{
    if (!validKey(channel, note))
        return;
    if (insert_) {
        const int key = channel * midiNotes + note;
        heldKeys_[key] = 0;
        if (key == followKey_) {
            updateFollowKey();
            tuneInsert();
        }
        return;
    }
    for (Voice& voice : voices_)
        if (voice.channel == channel && voice.note == note)
            voice.held = false;
}

void Engine::allNotesOff(int channel, bool immediate)
{
    if (channel < 0 || channel >= 16)
        return;
    if (insert_) {
        const auto first = heldKeys_.begin() + channel * midiNotes;
        std::fill(first, first + midiNotes, 0);
        updateFollowKey();
        tuneInsert();
        if (immediate) {
            for (Bank& bank : insertBanks_) {
                bank.real.fill(0.0f);
                bank.imag.fill(0.0f);
            }
            filter_ = {};
        }
        return;
    }
    for (Voice& voice : voices_) {
        if (voice.channel == channel) {
            voice.held = false;
            if (immediate)
                voice = {};
        }
    }
}

void Engine::updateFollowKey()
{
    const auto latest = std::max_element(heldKeys_.begin(), heldKeys_.end());
    followKey_ = *latest == 0 ? -1 : static_cast<int>(latest - heldKeys_.begin());
}

void Engine::tuneInsert()
{
    const int note = params_[Follow] > 0.0f && followKey_ >= 0
                         ? followKey_ % midiNotes : static_cast<int>(params_[Root]);
    if (insertNote_ == note)
        return;
    insertNote_ = note;
    configureBank(insertBanks_[0], note, -.42f);
    configureBank(insertBanks_[1], note, .42f);
}

float Engine::sine(float cycles) const
{
    const float sample = wrap(cycles) * sineSize;
    const int index = static_cast<int>(sample);
    if (index == sineSize)
        return 0.0f;
    return lerp(sineTable_[index], sineTable_[index + 1], sample - static_cast<float>(index));
}

float Engine::excitation(Voice& voice) const
{
    // With either struck source the envelope is allowed to finish after note-off.
    // Bow keeps driving the modes for as long as the key is held.
    float force = 0.0f;
    const bool bowing = exciter_ == Bow;
    if (bowing || voice.burst > silence) {
        voice.noise += voice.noiseRate * (whiteNoise(voice.random) - voice.noise);
        switch (exciter_) {
        case Mallet:
            force = voice.pulse * (1.0f - voice.contactLoss) * (1.03f + .24f * voice.noise);
            break;
        case Noise:
            force = .105f * voice.burst * voice.noise;
            break;
        case Pluck:
            force = voice.pulse * (1.0f - pluckLoss_) * (.82f + .35f * voice.noise);
            break;
        case Bow:
            voice.bow += (voice.held ? voice.bowRate : bowRelease_)
                       * ((voice.held ? 1.0f : 0.0f) - voice.bow);
            force = voice.bow * voice.noise * .0105f + .019f * voice.burst * voice.noise;
            break;
        }
    }
    if (voice.burst > silence) {
        voice.pulse *= exciter_ == Pluck ? pluckLoss_ : voice.contactLoss;
        voice.burst *= burstLoss_;
    }
    if (voice.fmEnvelope > silence && !fmModes_ && fmDepth_ > 0.0f) {
        const float mod = sine(voice.bank.modPhase);
        const float fm = sine(voice.fmCarrier + .43f * fmDepth_ * mod);
        voice.fmCarrier = wrap(voice.fmCarrier + voice.fmStep);
        voice.bank.modPhase = wrap(voice.bank.modPhase + voice.bank.modStep);
        force += .021f * fmDepth_ * fm * voice.fmEnvelope;
    }
    voice.fmEnvelope *= fmLoss_;
    return force * voice.level;
}

Engine::Stereo Engine::processBank(Bank& bank, float force) const
{
    Stereo sum;
    if (bank.modes == 0)
        return sum;

    const bool modulated = fmModes_ && fmDepth_ > 0.0f && bank.modes > 1;
    // Advance the fundamental normally. The upper modes can rotate in a shared
    // frame, which shifts their instantaneous pole angles without changing radii.
    auto step = [&bank](int i, float inputReal, float inputImag) {
        const float real = bank.real[i] * bank.cosine[i] - bank.imag[i] * bank.sine[i] + inputReal;
        const float imag = bank.real[i] * bank.sine[i] + bank.imag[i] * bank.cosine[i] + inputImag;
        bank.real[i] = real;
        bank.imag[i] = imag;
        return imag;
    };

    const float root = step(0, force * bank.inputGain[0], 0.0f);
    sum = {root * bank.left[0], root * bank.right[0]};
    if (!modulated) {
        for (int i = 1; i < bank.modes; ++i) {
            const float mode = step(i, force * bank.inputGain[i], 0.0f);
            sum.left += mode * bank.left[i];
            sum.right += mode * bank.right[i];
        }
        return sum;
    }

    const float phase = .19f * fmDepth_ * sine(bank.modPhase);
    bank.modPhase = wrap(bank.modPhase + bank.modStep);
    const float rotationSin = sine(phase);
    const float rotationCos = sine(phase + .25f);
    Stereo inPhase, quadrature;
    for (int i = 1; i < bank.modes; ++i) {
        const float feed = force * bank.inputGain[i];
        const float imag = step(i, rotationCos * feed, -rotationSin * feed);
        inPhase.left += imag * bank.left[i];
        inPhase.right += imag * bank.right[i];
        quadrature.left += bank.real[i] * bank.left[i];
        quadrature.right += bank.real[i] * bank.right[i];
    }
    sum.left += rotationCos * inPhase.left + rotationSin * quadrature.left;
    sum.right += rotationCos * inPhase.right + rotationSin * quadrature.right;
    return sum;
}

Engine::Stereo Engine::processVoice(Voice& voice) const
{
    if (voice.note < 0)
        return {};
    // Rotate the root before its usual lossy pole step to model the transient
    // tension of a struck Twin head without changing the pole radius.
    if (voice.tensionStep > 0.0f) {
        const float s = sine(voice.tensionStep), c = sine(voice.tensionStep + .25f);
        const float real = voice.bank.real[0];
        voice.bank.real[0] = c * real - s * voice.bank.imag[0];
        voice.bank.imag[0] = s * real + c * voice.bank.imag[0];
        voice.tensionStep *= tensionLoss_;
        if (voice.tensionStep < 1.0e-6f)
            voice.tensionStep = 0.0f;
    }
    Stereo sample = processBank(voice.bank, excitation(voice));
    sample.left += voice.fade.left;
    sample.right += voice.fade.right;
    voice.fade.left *= fadeLoss_;
    voice.fade.right *= fadeLoss_;
    voice.last = sample;
    voice.energy += .004f * (std::max(std::fabs(sample.left), std::fabs(sample.right)) - voice.energy);
    if (!(voice.held && exciter_ == Bow) && --voice.remaining <= 0)
        voice.note = -1;
    return sample;
}

Engine::Stereo Engine::processInsert(Stereo dry)
{
    inputLow_.left += hpRate_ * (dry.left - inputLow_.left);
    inputLow_.right += hpRate_ * (dry.right - inputLow_.right);
    const Stereo left = processBank(insertBanks_[0], clip(dry.left - inputLow_.left));
    const Stereo right = processBank(insertBanks_[1], clip(dry.right - inputLow_.right));
    // Feed the two inputs into independent banks so the wet path retains side information.
    const float cross = .26f - .16f * unit(params_[Spread]);
    return {lerp(left.left, right.left, cross), lerp(right.right, left.right, cross)};
}

Engine::Stereo Engine::finish(Stereo wet, Stereo dry)
{
    filter_.left += toneRate_ * (wet.left - filter_.left);
    filter_.right += toneRate_ * (wet.right - filter_.right);
    const float driveGain = 1.0f + 4.0f * drive_ * drive_;
    if (insert_)
        return mixInsert(dry, driveGain);
    const float gain = .62f * level_ * driveGain;
    return {clip(filter_.left * gain), clip(filter_.right * gain)};
}

Engine::Stereo Engine::mixInsert(Stereo dry, float driveGain)
{
    // Measure the mixed signal at the factory Level so Level still trims the wet path.
    // Measuring after the mix also covers cancellation between the dry and resonant paths.
    const auto blend = [&](float gain) -> Stereo {
        return {lerp(dry.left, clip(filter_.left * gain), mix_),
                lerp(dry.right, clip(filter_.right * gain), mix_)};
    };
    const float nominalLevel = unit(parameterInfo[Level].initial);
    const Stereo nominal = blend(nominalLevel * driveGain);
    const auto power = [](Stereo s) { return .5f * (s.left * s.left + s.right * s.right); };
    dryPower_ += powerRate_ * (power(dry) - dryPower_);
    mixPower_ += powerRate_ * (power(nominal) - mixPower_);
    if (makeupFrames_ == 0) {
        // A power floor fades the correction out near silence. The boost tops out at +16 dB.
        constexpr float floor = 1.0e-6f;
        makeupTarget_ = std::clamp(std::sqrt((dryPower_ + floor) / (mixPower_ + floor)), .25f, 6.31f);
        makeupFrames_ = 32;
    }
    --makeupFrames_;
    makeupGain_ += makeupRate_ * (makeupTarget_ - makeupGain_);
    if (mix_ == 0.0f)
        return dry;

    const Stereo mixed = level_ == nominalLevel ? nominal : blend(level_ * driveGain);
    const float gain = lerp(1.0f, makeupGain_, std::min(mix_ * 8.0f, 1.0f));
    const float peak = std::max(std::fabs(mixed.left), std::fabs(mixed.right));
    // Preserve the stereo image and keep added gain within the available headroom.
    const float limited = gain * peak > 1.0f ? std::min(gain, 1.0f / std::min(peak, 1.0f)) : gain;
    return {mixed.left * limited, mixed.right * limited};
}

void Engine::render(float* outLeft, float* outRight, int frames, const float* inLeft, const float* inRight)
{
    const FlushDenormals flush;
    const float level = unit(params_[Level]);
    const float drive = unit(params_[Drive]);
    const float mix = unit(params_[Mix]);
    for (int i = 0; i < frames; ++i) {
        level_ += smooth_ * (level - level_);
        drive_ += smooth_ * (drive - drive_);
        Stereo dry, wet;
        if (insert_) {
            mix_ += smooth_ * (mix - mix_);
            if (std::fabs(mix - mix_) < 1.0e-6f)
                mix_ = mix;
            if (inLeft && std::isfinite(inLeft[i]))
                dry.left = std::clamp(inLeft[i], -8.0f, 8.0f);
            if (inRight && std::isfinite(inRight[i]))
                dry.right = std::clamp(inRight[i], -8.0f, 8.0f);
            wet = processInsert(dry);
        } else {
            for (Voice& voice : voices_) {
                const Stereo sample = processVoice(voice);
                wet.left += sample.left;
                wet.right += sample.right;
            }
        }
        const Stereo sample = finish(wet, dry);
        if (outLeft)
            outLeft[i] = quiet(sample.left);
        if (outRight)
            outRight[i] = quiet(sample.right);
    }
}

int Engine::activeVoices() const
{
    return static_cast<int>(std::count_if(voices_.begin(), voices_.end(),
                                         [](const Voice& voice) { return voice.note >= 0; }));
}

bool Engine::noteHeld(int channel, int note) const
{
    if (!validKey(channel, note))
        return false;
    if (insert_)
        return heldKeys_[channel * midiNotes + note] != 0;
    return std::any_of(voices_.begin(), voices_.end(), [channel, note](const Voice& voice) {
        return voice.held && voice.channel == channel && voice.note == note;
    });
}

} // namespace resonator
