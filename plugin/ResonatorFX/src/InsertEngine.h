#pragma once

#include "../../../dsp/Models.h"
#include "InsertParameters.h"

#include <cstdint>

namespace resonator::fx {

class InsertEngine {
public:
    InsertEngine();

    void prepare(double sampleRate);
    void reset(bool fadeFromLast = false);
    void setParameters(const Parameters& values);
    void noteOn(int channel, int note, int velocity);
    void noteOff(int channel, int note);
    void allNotesOff(int channel, bool immediate);
    void render(float* outLeft, float* outRight, int frames, const float* inLeft, const float* inRight);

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
    };

    static constexpr int sineSize = 1024;
    static constexpr int midiNotes = 128;
    float rate_ = 48000.0f;
    Parameters params_ = defaultParameters();
    std::array<float, sineSize + 1> sineTable_ {};
    std::array<Bank, 2> insertBanks_ {};
    std::array<std::uint64_t, 16 * midiNotes> heldKeys_ {};
    std::uint64_t eventCount_ = 0;
    int followKey_ = -1;
    int insertNote_ = -1;
    float fmDepth_ = 0.0f;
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
    int fadeLength_ = 0;
    int fadeRemaining_ = 0;
    bool fadePending_ = false;
    bool hasOutput_ = false;
    Stereo previousOutput_, fadeOffset_;

    void updateSettings();
    void configureBank(Bank& bank, int note, float pan);
    void tuneInsert();
    void updateFollowKey();
    float sine(float cycles) const;
    Stereo processBank(Bank& bank, float force) const;
    Stereo processInsert(Stereo dry);
    Stereo mixInsert(Stereo dry, float driveGain);
    Stereo smoothTransition(Stereo output);
};

} // namespace resonator::fx
