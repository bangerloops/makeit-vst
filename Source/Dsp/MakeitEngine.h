#pragma once

#include "../Parameters.h"
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <vector>

namespace makeit
{

// Allocation-free Transposed Direct Form II biquad filter
struct Biquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;

    void reset() noexcept { z1 = 0.0f; z2 = 0.0f; }

    inline float process(float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void setBypass() noexcept
    {
        b0 = 1.0f; b1 = 0.0f; b2 = 0.0f;
        a1 = 0.0f; a2 = 0.0f;
    }

    void setHighPass(double sampleRate, double freqHz, double q = 0.70710678) noexcept;
    void setLowPass(double sampleRate, double freqHz, double q = 0.70710678) noexcept;
    void setBandPass(double sampleRate, double freqHz, double q = 1.0) noexcept;
    void setPeak(double sampleRate, double freqHz, double q, double gainDb) noexcept;
    void setLowShelf(double sampleRate, double freqHz, double q, double gainDb) noexcept;
    void setHighShelf(double sampleRate, double freqHz, double q, double gainDb) noexcept;
    void setAllPass(double sampleRate, double freqHz, double q = 0.70710678) noexcept;
};

class MakeitEngine
{
public:
    MakeitEngine() = default;

    void prepare(double sampleRate, int maxBlockSize, int numChannels);
    void reset();

    void setTargetValues(const std::array<float, kNumIntentions>& values, bool bypass);

    // Processes audio in-place with zero heap allocations.
    void process(juce::AudioBuffer<float>& buffer);

private:
    static constexpr int kMaxChannels = 2;
    static constexpr int kControlSubBlock = 32;

    double sr = 48000.0;
    int maxBlock = 512;
    int channels = 2;

    std::array<juce::SmoothedValue<float>, kNumIntentions> smoothed;
    juce::SmoothedValue<float> bypassSmooth;

    // Pre-allocated scratch buffers (never allocated in process)
    juce::AudioBuffer<float> dryBuffer;
    juce::AudioBuffer<float> reverbBuffer;

    // Pre-delay ring buffer for MORE SPACE
    std::array<std::vector<float>, kMaxChannels> preDelayBuf;
    int preDelayLength = 1;
    int preDelayWritePos = 0;

    // Per-channel filter states
    struct ChannelState
    {
        // CLEANER
        Biquad cleanerHpf;
        Biquad cleanerMud;
        Biquad cleanerBox;

        // TIGHTER
        Biquad tighterHpf;
        float tightFastEnv = 0.0f;
        float tightSlowEnv = 0.0f;
        float tightCompEnv = 0.0f;

        // PUNCHIER
        Biquad punchBell;
        float punchFastEnv = 0.0f;
        float punchSlowEnv = 0.0f;

        // DEEPER
        Biquad deeperShelf;
        Biquad deeperSubLpf;
        Biquad deeperSubHpf;

        // FULLER
        Biquad fullerBody;
        Biquad fullerMudGuard;
        Biquad fullerSatLpf;

        // WARMER
        Biquad warmerDcBlock;
        Biquad warmerWarmBell;
        Biquad warmerHighSilk;

        // SMOOTHER
        Biquad smootherDetectBp;
        Biquad smootherDynCut;
        Biquad smootherStaticSilk;
        float smootherEnv = 0.0f;

        // MORE PRESENCE
        Biquad presenceMainBell;
        Biquad presenceArticBell;
        Biquad presenceBandBp;
        float presenceEnv = 0.0f;

        // BRIGHTER
        Biquad brighterShelf;
        Biquad brighterAirHpf;
        Biquad brighterGuardLpf;

        // WIDER (Side filters + mono-safe micro-decorrelator)
        Biquad widerSideHpf;
        Biquad widerDecorrelateAp1;
        Biquad widerDecorrelateAp2;
        Biquad widerDecorrelateHpf;

        // MORE SPACE send filters
        Biquad spaceSendHpf;
        Biquad spaceSendLpf;

        void reset() noexcept
        {
            cleanerHpf.reset(); cleanerMud.reset(); cleanerBox.reset();
            tighterHpf.reset();
            tightFastEnv = tightSlowEnv = tightCompEnv = 0.0f;
            punchBell.reset();
            punchFastEnv = punchSlowEnv = 0.0f;
            deeperShelf.reset(); deeperSubLpf.reset(); deeperSubHpf.reset();
            fullerBody.reset(); fullerMudGuard.reset(); fullerSatLpf.reset();
            warmerDcBlock.reset(); warmerWarmBell.reset(); warmerHighSilk.reset();
            smootherDetectBp.reset(); smootherDynCut.reset(); smootherStaticSilk.reset();
            smootherEnv = 0.0f;
            presenceMainBell.reset(); presenceArticBell.reset(); presenceBandBp.reset();
            presenceEnv = 0.0f;
            brighterShelf.reset(); brighterAirHpf.reset(); brighterGuardLpf.reset();
            widerSideHpf.reset(); widerDecorrelateAp1.reset(); widerDecorrelateAp2.reset(); widerDecorrelateHpf.reset();
            spaceSendHpf.reset(); spaceSendLpf.reset();
        }
    };

    std::array<ChannelState, kMaxChannels> chState;

    // Linked stereo limiter state for LOUDER / safety ceiling
    float limiterGain = 1.0f;

    // Envelope coefficients (computed in prepare)
    float coeffTightFastAtk = 0.0f, coeffTightFastRel = 0.0f;
    float coeffTightSlowAtk = 0.0f, coeffTightSlowRel = 0.0f;
    float coeffTightCompAtk = 0.0f, coeffTightCompRel = 0.0f;

    float coeffPunchFastAtk = 0.0f, coeffPunchFastRel = 0.0f;
    float coeffPunchSlowAtk = 0.0f, coeffPunchSlowRel = 0.0f;

    float coeffSmoothAtk = 0.0f, coeffSmoothRel = 0.0f;
    float coeffPresenceAtk = 0.0f, coeffPresenceRel = 0.0f;
    float coeffLimitAtk = 0.0f, coeffLimitRel = 0.0f;

    // Stereo reverb for MORE SPACE
    juce::dsp::Reverb reverb;
    juce::dsp::Reverb::Parameters reverbParams;
    float lastSpaceVal = -1.0f;

    void updateCoefficients(const std::array<float, kNumIntentions>& v, float smootherDynDb) noexcept;
    static float timeToCoeff(double sampleRate, double timeMs) noexcept;
};

} // namespace makeit
