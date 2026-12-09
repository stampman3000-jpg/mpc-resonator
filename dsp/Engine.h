#pragma once

#include "Parameters.h"

#include <array>
#include <cstdint>

namespace resonator {

inline constexpr int voiceCount = 8;
inline constexpr int modeCount = 16;

class Engine {
public:
    Engine();

    void prepare(double sampleRate);
    void reset();
    void setParameters(const Parameters& values);
    void noteOn(int channel, int note, int velocity);
    void noteOff(int channel, int note);
    void allNotesOff(int channel, bool immediate);
    void render(float* outLeft, float* outRight, int frames);

    int activeVoices() const;
    bool noteHeld(int channel, int note) const;

private:
    struct Stereo {
        float left = 0.0f;
        float right = 0.0f;
    };

    struct Bank {
        std::array<float, modeCount> real {}, imag {};
        std::array<float, modeCount> cosine {}, sine {};
        std::array<float, modeCount> left {}, right {}, inputGain {};
        int modes = 0;
        float modPhase = 0.0f;
        float modStep = 0.0f;
        int tailFrames = 0;
    };

    struct Voice {
        Bank bank;
        Stereo last, fade;
        float energy = 0.0f;
        float level = 0.0f;
        float velocity = 0.0f;
        float pulse = 0.0f;
        float burst = 0.0f;
        float bow = 0.0f;
        float noise = 0.0f;
        float fmEnvelope = 0.0f;
        float contactLoss = 0.0f;
        float noiseRate = 0.0f;
        float bowRate = 0.0f;
        float fmCarrier = 0.0f;
        float fmStep = 0.0f;
        float tensionStep = 0.0f;
        std::uint32_t random = 1;
        std::uint64_t started = 0;
        int remaining = 0;
        int channel = 0;
        int note = -1;
        bool held = false;
    };

    struct PoleShape {
        float ratio, radius, duration, gain, pickup, attenuation;
    };

    static constexpr int sineSize = 1024;
    float rate_ = 48000.0f;
    Parameters params_ = defaultParameters();
    std::array<float, sineSize + 1> sineTable_ {};
    std::array<Voice, voiceCount> voices_ {};
    std::uint64_t eventCount_ = 0;
    int exciter_ = Mallet;
    float fmDepth_ = 0.0f;
    bool fmModes_ = true;
    float burstLoss_ = 0.0f;
    float fmLoss_ = 0.0f;
    float pluckLoss_ = 0.0f;
    float bowRelease_ = 0.0f;
    float tensionLoss_ = 0.0f;
    float fadeLoss_ = 0.0f;
    float smooth_ = 0.0f;
    float toneRate_ = 0.0f;
    float level_ = 0.0f;
    float drive_ = 0.0f;
    Stereo filter_;
    std::array<PoleShape, modeCount> poleShapes_ {};
    bool poleShapesCurrent_ = false;

    void updateSettings();
    void updatePoleShapes();
    void configureBank(Bank& bank, int note, float pan);
    void configureVoice(Voice& voice);
    Voice& pickVoice();

    float sine(float cycles) const;
    float excitation(Voice& voice) const;
    Stereo processBank(Bank& bank, float force) const;
    Stereo processVoice(Voice& voice) const;
    Stereo finish(Stereo sample);
};

} // namespace resonator
