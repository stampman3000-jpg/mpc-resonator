#pragma once

#include "Parameters.h"

#include <array>
#include <cstdint>

namespace resonator {

inline constexpr int voiceCount = 8;
inline constexpr int modeCount = 16;

class Engine {
public:
    explicit Engine(bool insert = false);

    void prepare(double sampleRate);
    void reset();
    void setParameters(const Parameters& values);
    void noteOn(int channel, int note, int velocity);
    void noteOff(int channel, int note);
    void allNotesOff(int channel, bool immediate);
    void render(float* outLeft, float* outRight, int frames,
                const float* inLeft = nullptr, const float* inRight = nullptr);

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

    static constexpr int sineSize = 1024;
    static constexpr int midiNotes = 128;
    bool insert_;
    float rate_ = 48000.0f;
    Parameters params_ = defaultParameters();
    std::array<float, sineSize + 1> sineTable_ {};
    std::array<Voice, voiceCount> voices_ {};
    std::array<Bank, 2> insertBanks_ {};
    std::array<std::uint64_t, 16 * midiNotes> heldKeys_ {};
    std::uint64_t eventCount_ = 0;
    int followKey_ = -1;
    int insertNote_ = -1;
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
    float hpRate_ = 0.0f;
    float toneRate_ = 0.0f;
    float mix_ = 0.0f;
    float level_ = 0.0f;
    float drive_ = 0.0f;
    Stereo filter_, inputLow_;
    float powerRate_ = 0.0f;
    float makeupRate_ = 0.0f;
    float dryPower_ = 0.0f;
    float mixPower_ = 0.0f;
    float makeupTarget_ = 1.0f;
    float makeupGain_ = 1.0f;
    int makeupFrames_ = 0;

    void updateSettings();
    void configureBank(Bank& bank, int note, float pan);
    void configureVoice(Voice& voice);
    void tuneInsert();
    void updateFollowKey();
    Voice& pickVoice();

    float sine(float cycles) const;
    float excitation(Voice& voice) const;
    Stereo processBank(Bank& bank, float force) const;
    Stereo processVoice(Voice& voice) const;
    Stereo processInsert(Stereo dry);
    Stereo mixInsert(Stereo dry, float driveGain);
    Stereo finish(Stereo wet, Stereo dry);
};

} // namespace resonator
