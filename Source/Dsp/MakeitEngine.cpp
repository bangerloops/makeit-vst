#include "MakeitEngine.h"
#include <algorithm>

namespace makeit
{

namespace
{
constexpr double kPi = 3.14159265358979323846;

inline float fastTanh(float x) noexcept
{
    return std::tanh(x);
}

inline float dbToGain(float db) noexcept
{
    return std::pow(10.0f, db * 0.05f);
}

inline float sanitize(float x) noexcept
{
    if (!std::isfinite(x))
        return 0.0f;
    return juce::jlimit(-16.0f, 16.0f, x);
}
} // namespace

//==============================================================================
// Biquad coefficient designers (Audio EQ Cookbook)
//==============================================================================
void Biquad::setHighPass(double sampleRate, double freqHz, double q) noexcept
{
    const double fc = juce::jlimit(10.0, sampleRate * 0.45, freqHz);
    const double w0 = 2.0 * kPi * fc / sampleRate;
    const double cosw = std::cos(w0);
    const double sinw = std::sin(w0);
    const double alpha = sinw / (2.0 * q);
    const double a0Inv = 1.0 / (1.0 + alpha);

    b0 = static_cast<float>(((1.0 + cosw) * 0.5) * a0Inv);
    b1 = static_cast<float>((-(1.0 + cosw)) * a0Inv);
    b2 = static_cast<float>(((1.0 + cosw) * 0.5) * a0Inv);
    a1 = static_cast<float>((-2.0 * cosw) * a0Inv);
    a2 = static_cast<float>((1.0 - alpha) * a0Inv);
}

void Biquad::setLowPass(double sampleRate, double freqHz, double q) noexcept
{
    const double fc = juce::jlimit(10.0, sampleRate * 0.45, freqHz);
    const double w0 = 2.0 * kPi * fc / sampleRate;
    const double cosw = std::cos(w0);
    const double sinw = std::sin(w0);
    const double alpha = sinw / (2.0 * q);
    const double a0Inv = 1.0 / (1.0 + alpha);

    b0 = static_cast<float>(((1.0 - cosw) * 0.5) * a0Inv);
    b1 = static_cast<float>((1.0 - cosw) * a0Inv);
    b2 = static_cast<float>(((1.0 - cosw) * 0.5) * a0Inv);
    a1 = static_cast<float>((-2.0 * cosw) * a0Inv);
    a2 = static_cast<float>((1.0 - alpha) * a0Inv);
}

void Biquad::setBandPass(double sampleRate, double freqHz, double q) noexcept
{
    const double fc = juce::jlimit(20.0, sampleRate * 0.45, freqHz);
    const double w0 = 2.0 * kPi * fc / sampleRate;
    const double cosw = std::cos(w0);
    const double sinw = std::sin(w0);
    const double alpha = sinw / (2.0 * q);
    const double a0Inv = 1.0 / (1.0 + alpha);

    b0 = static_cast<float>(alpha * a0Inv);
    b1 = 0.0f;
    b2 = static_cast<float>(-alpha * a0Inv);
    a1 = static_cast<float>((-2.0 * cosw) * a0Inv);
    a2 = static_cast<float>((1.0 - alpha) * a0Inv);
}

void Biquad::setPeak(double sampleRate, double freqHz, double q, double gainDb) noexcept
{
    if (std::abs(gainDb) < 1e-4)
    {
        setBypass();
        return;
    }

    const double fc = juce::jlimit(15.0, sampleRate * 0.45, freqHz);
    const double A = std::pow(10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * fc / sampleRate;
    const double cosw = std::cos(w0);
    const double sinw = std::sin(w0);
    const double alpha = sinw / (2.0 * q);
    const double a0Inv = 1.0 / (1.0 + alpha / A);

    b0 = static_cast<float>((1.0 + alpha * A) * a0Inv);
    b1 = static_cast<float>((-2.0 * cosw) * a0Inv);
    b2 = static_cast<float>((1.0 - alpha * A) * a0Inv);
    a1 = static_cast<float>((-2.0 * cosw) * a0Inv);
    a2 = static_cast<float>((1.0 - alpha / A) * a0Inv);
}

void Biquad::setLowShelf(double sampleRate, double freqHz, double q, double gainDb) noexcept
{
    if (std::abs(gainDb) < 1e-4)
    {
        setBypass();
        return;
    }

    const double fc = juce::jlimit(15.0, sampleRate * 0.45, freqHz);
    const double A = std::pow(10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * fc / sampleRate;
    const double cosw = std::cos(w0);
    const double sinw = std::sin(w0);
    const double alpha = sinw / (2.0 * q);
    const double twoSqrtAAlpha = 2.0 * std::sqrt(A) * alpha;

    const double a0 = (A + 1.0) + (A - 1.0) * cosw + twoSqrtAAlpha;
    const double a0Inv = 1.0 / a0;

    b0 = static_cast<float>((A * ((A + 1.0) - (A - 1.0) * cosw + twoSqrtAAlpha)) * a0Inv);
    b1 = static_cast<float>((2.0 * A * ((A - 1.0) - (A + 1.0) * cosw)) * a0Inv);
    b2 = static_cast<float>((A * ((A + 1.0) - (A - 1.0) * cosw - twoSqrtAAlpha)) * a0Inv);
    a1 = static_cast<float>((-2.0 * ((A - 1.0) + (A + 1.0) * cosw)) * a0Inv);
    a2 = static_cast<float>(((A + 1.0) + (A - 1.0) * cosw - twoSqrtAAlpha) * a0Inv);
}

void Biquad::setHighShelf(double sampleRate, double freqHz, double q, double gainDb) noexcept
{
    if (std::abs(gainDb) < 1e-4)
    {
        setBypass();
        return;
    }

    const double fc = juce::jlimit(20.0, sampleRate * 0.45, freqHz);
    const double A = std::pow(10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * fc / sampleRate;
    const double cosw = std::cos(w0);
    const double sinw = std::sin(w0);
    const double alpha = sinw / (2.0 * q);
    const double twoSqrtAAlpha = 2.0 * std::sqrt(A) * alpha;

    const double a0 = (A + 1.0) - (A - 1.0) * cosw + twoSqrtAAlpha;
    const double a0Inv = 1.0 / a0;

    b0 = static_cast<float>((A * ((A + 1.0) + (A - 1.0) * cosw + twoSqrtAAlpha)) * a0Inv);
    b1 = static_cast<float>((-2.0 * A * ((A - 1.0) + (A + 1.0) * cosw)) * a0Inv);
    b2 = static_cast<float>((A * ((A + 1.0) + (A - 1.0) * cosw - twoSqrtAAlpha)) * a0Inv);
    a1 = static_cast<float>((2.0 * ((A - 1.0) - (A + 1.0) * cosw)) * a0Inv);
    a2 = static_cast<float>(((A + 1.0) - (A - 1.0) * cosw - twoSqrtAAlpha) * a0Inv);
}

void Biquad::setAllPass(double sampleRate, double freqHz, double q) noexcept
{
    const double fc = juce::jlimit(20.0, sampleRate * 0.45, freqHz);
    const double w0 = 2.0 * kPi * fc / sampleRate;
    const double cosw = std::cos(w0);
    const double sinw = std::sin(w0);
    const double alpha = sinw / (2.0 * q);
    const double a0Inv = 1.0 / (1.0 + alpha);

    b0 = static_cast<float>((1.0 - alpha) * a0Inv);
    b1 = static_cast<float>((-2.0 * cosw) * a0Inv);
    b2 = static_cast<float>((1.0 + alpha) * a0Inv);
    a1 = static_cast<float>((-2.0 * cosw) * a0Inv);
    a2 = static_cast<float>((1.0 - alpha) * a0Inv);
}

//==============================================================================
// MakeitEngine
//==============================================================================
float MakeitEngine::timeToCoeff(double sampleRate, double timeMs) noexcept
{
    if (timeMs <= 0.0)
        return 0.0f;
    return static_cast<float>(std::exp(-1.0 / (sampleRate * (timeMs * 0.001))));
}

void MakeitEngine::prepare(double sampleRate, int maxBlockSize, int numChannels)
{
    sr = std::max(8000.0, sampleRate);
    maxBlock = std::max(1, maxBlockSize);
    channels = juce::jlimit(1, kMaxChannels, numChannels);

    for (auto& s : smoothed)
        s.reset(sr, 0.025); // 25 ms smooth parameter ramps

    bypassSmooth.reset(sr, 0.015); // 15 ms click-free bypass crossfade

    dryBuffer.setSize(kMaxChannels, maxBlock, false, true, true);
    reverbBuffer.setSize(kMaxChannels, maxBlock, false, true, true);

    // 18 ms pre-delay for MORE SPACE
    preDelayLength = std::max(1, static_cast<int>(std::round(sr * 0.018)));
    for (int ch = 0; ch < kMaxChannels; ++ch)
        preDelayBuf[ch].assign(static_cast<size_t>(preDelayLength), 0.0f);
    preDelayWritePos = 0;

    // Envelope coefficients
    coeffTightFastAtk = timeToCoeff(sr, 2.5);
    coeffTightFastRel = timeToCoeff(sr, 40.0);
    coeffTightSlowAtk = timeToCoeff(sr, 18.0);
    coeffTightSlowRel = timeToCoeff(sr, 180.0);
    coeffTightCompAtk = timeToCoeff(sr, 5.0);
    coeffTightCompRel = timeToCoeff(sr, 75.0);

    coeffPunchFastAtk = timeToCoeff(sr, 1.2);
    coeffPunchFastRel = timeToCoeff(sr, 22.0);
    coeffPunchSlowAtk = timeToCoeff(sr, 22.0);
    coeffPunchSlowRel = timeToCoeff(sr, 150.0);

    coeffSmoothAtk = timeToCoeff(sr, 4.0);
    coeffSmoothRel = timeToCoeff(sr, 65.0);

    coeffPresenceAtk = timeToCoeff(sr, 8.0);
    coeffPresenceRel = timeToCoeff(sr, 90.0);

    coeffLimitAtk = timeToCoeff(sr, 0.25);
    coeffLimitRel = timeToCoeff(sr, 55.0);

    // Static / fixed-frequency filters
    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        auto& st = chState[ch];
        st.tighterHpf.setHighPass(sr, 45.0, 0.707);
        st.deeperSubLpf.setLowPass(sr, 115.0, 0.707);
        st.deeperSubHpf.setHighPass(sr, 28.0, 0.707);
        st.fullerSatLpf.setLowPass(sr, 320.0, 0.707);
        st.warmerDcBlock.setHighPass(sr, 12.0, 0.707);
        st.smootherDetectBp.setBandPass(sr, 3800.0, 0.9);
        st.presenceBandBp.setBandPass(sr, 2000.0, 0.75);
        st.brighterAirHpf.setHighPass(sr, 6500.0, 0.707);
        st.brighterGuardLpf.setLowPass(sr, std::min(18500.0, sr * 0.44), 0.707);
        st.widerSideHpf.setHighPass(sr, 180.0, 0.707);
        st.widerDecorrelateAp1.setAllPass(sr, 520.0, 0.8);
        st.widerDecorrelateAp2.setAllPass(sr, 1950.0, 0.8);
        st.widerDecorrelateHpf.setHighPass(sr, 320.0, 0.707);
        st.spaceSendHpf.setHighPass(sr, 160.0, 0.707);
        st.spaceSendLpf.setLowPass(sr, 7500.0, 0.707);
    }

    juce::dsp::ProcessSpec spec { sr, static_cast<juce::uint32>(maxBlock), 2 };
    reverb.prepare(spec);
    reverbParams.roomSize = 0.5f;
    reverbParams.damping = 0.55f;
    reverbParams.wetLevel = 1.0f;
    reverbParams.dryLevel = 0.0f;
    reverbParams.width = 1.0f;
    reverbParams.freezeMode = 0.0f;
    reverb.setParameters(reverbParams);
    lastSpaceVal = -1.0f;

    reset();
}

void MakeitEngine::reset()
{
    for (auto& st : chState)
        st.reset();
    for (auto& buf : preDelayBuf)
        std::fill(buf.begin(), buf.end(), 0.0f);
    preDelayWritePos = 0;
    limiterGain = 1.0f;
    reverb.reset();
}

void MakeitEngine::setTargetValues(const std::array<float, kNumIntentions>& values, bool bypass)
{
    for (int i = 0; i < kNumIntentions; ++i)
        smoothed[i].setTargetValue(juce::jlimit(0.0f, 1.0f, values[i]));

    bypassSmooth.setTargetValue(bypass ? 1.0f : 0.0f);
}

void MakeitEngine::updateCoefficients(const std::array<float, kNumIntentions>& v, float smootherDynDb) noexcept
{
    const float vCleaner  = v[static_cast<int>(Intention::Cleaner)];
    const float vPunchier = v[static_cast<int>(Intention::Punchier)];
    const float vDeeper   = v[static_cast<int>(Intention::Deeper)];
    const float vFuller   = v[static_cast<int>(Intention::Fuller)];
    const float vWarmer   = v[static_cast<int>(Intention::Warmer)];
    const float vSmoother = v[static_cast<int>(Intention::Smoother)];
    const float vPresence = v[static_cast<int>(Intention::MorePresence)];
    const float vBrighter = v[static_cast<int>(Intention::Brighter)];

    // Soft headroom scaling when many tonal boosts are stacked simultaneously
    const float tonalStack = vDeeper + vFuller + vWarmer + vPresence + vBrighter;
    const float boostScale = (tonalStack > 2.0f) ? (1.0f / (1.0f + 0.12f * (tonalStack - 2.0f))) : 1.0f;

    for (int ch = 0; ch < channels; ++ch)
    {
        auto& st = chState[ch];

        // 1. CLEANER
        if (vCleaner > 1e-5f)
        {
            const double hpfFreq = 24.0 + 44.0 * static_cast<double>(vCleaner);
            st.cleanerHpf.setHighPass(sr, hpfFreq, 0.707);
            st.cleanerMud.setPeak(sr, 260.0, 1.15, -4.8 * vCleaner);
            st.cleanerBox.setPeak(sr, 480.0, 1.4, -1.8 * vCleaner);
        }

        // 3. PUNCHIER
        if (vPunchier > 1e-5f)
            st.punchBell.setPeak(sr, 100.0, 1.1, 2.2 * vPunchier * boostScale);

        // 4. DEEPER
        if (vDeeper > 1e-5f)
            st.deeperShelf.setLowShelf(sr, 78.0, 0.72, 5.5 * vDeeper * boostScale);

        // 5. FULLER
        if (vFuller > 1e-5f)
        {
            st.fullerBody.setPeak(sr, 185.0, 0.85, 4.2 * vFuller * boostScale);
            st.fullerMudGuard.setPeak(sr, 360.0, 1.5, -1.2 * vFuller);
        }

        // 6. WARMER
        if (vWarmer > 1e-5f)
        {
            st.warmerWarmBell.setPeak(sr, 220.0, 0.85, 1.8 * vWarmer * boostScale);
            st.warmerHighSilk.setHighShelf(sr, 9500.0, 0.7, -2.0 * vWarmer);
        }

        // 7. SMOOTHER (static silk + dynamic de-harsher)
        if (vSmoother > 1e-5f)
        {
            st.smootherDynCut.setPeak(sr, 3800.0, 1.0, static_cast<double>(smootherDynDb));
            st.smootherStaticSilk.setPeak(sr, 4400.0, 1.1, -1.4 * vSmoother);
        }

        // 8. MORE PRESENCE (forward midrange focus, distinct from BRIGHTER)
        if (vPresence > 1e-5f)
        {
            st.presenceMainBell.setPeak(sr, 2100.0, 1.15, 4.5 * vPresence * boostScale);
            st.presenceArticBell.setPeak(sr, 1150.0, 1.2, 1.4 * vPresence * boostScale);
        }

        // 9. BRIGHTER (air & top-end detail)
        if (vBrighter > 1e-5f)
            st.brighterShelf.setHighShelf(sr, 7200.0, 0.7, 6.0 * vBrighter * boostScale);
    }
}

void MakeitEngine::process(juce::AudioBuffer<float>& buffer)
{
    const int numSamples = buffer.getNumSamples();
    const int numCh = std::min(buffer.getNumChannels(), kMaxChannels);
    if (numSamples <= 0 || numCh <= 0)
        return;

    channels = numCh;

    // Fast path: if completely bypassed and not ramping, pass audio untouched
    if (!bypassSmooth.isSmoothing() && bypassSmooth.getCurrentValue() >= 0.9999f)
        return;

    // Check if ALL intentions are at 0 and not smoothing -> true transparent pass-through!
    bool anyActive = false;
    for (int i = 0; i < kNumIntentions; ++i)
    {
        if (smoothed[i].isSmoothing() || smoothed[i].getCurrentValue() > 1e-5f)
        {
            anyActive = true;
            break;
        }
    }

    if (!anyActive)
    {
        // Advance bypass smoother so it stays in sync, but do not alter audio at all
        bypassSmooth.skip(numSamples);
        return;
    }

    // Save dry input if bypass is active or ramping
    const bool needDry = bypassSmooth.isSmoothing() || bypassSmooth.getCurrentValue() > 1e-5f;
    if (needDry && dryBuffer.getNumSamples() >= numSamples)
    {
        for (int ch = 0; ch < numCh; ++ch)
            dryBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);
    }

    // Check if MORE SPACE is active anywhere in this block
    const bool spaceActive = smoothed[static_cast<int>(Intention::MoreSpace)].isSmoothing()
                          || smoothed[static_cast<int>(Intention::MoreSpace)].getCurrentValue() > 1e-5f;

    // Process in small sub-blocks so filter coefficients track smooth ramps cleanly
    int pos = 0;
    while (pos < numSamples)
    {
        const int blockLen = std::min(kControlSubBlock, numSamples - pos);

        // Snapshot current values for coefficient updates at sub-block start
        std::array<float, kNumIntentions> vNow;
        for (int i = 0; i < kNumIntentions; ++i)
            vNow[i] = smoothed[i].getCurrentValue();

        // Compute dynamic smoother cut from current envelope
        float smoothEnvMax = chState[0].smootherEnv;
        if (numCh > 1)
            smoothEnvMax = std::max(smoothEnvMax, chState[1].smootherEnv);
        const float vSmootherNow = vNow[static_cast<int>(Intention::Smoother)];
        const float smoothExcess = std::max(0.0f, smoothEnvMax - 0.04f);
        const float smootherDynDb = -6.5f * vSmootherNow * std::min(1.0f, smoothExcess * 7.5f);

        updateCoefficients(vNow, smootherDynDb);

        // Update reverb parameters when MORE SPACE changes meaningfully
        if (spaceActive)
        {
            const float sp = vNow[static_cast<int>(Intention::MoreSpace)];
            if (std::abs(sp - lastSpaceVal) > 0.01f)
            {
                reverbParams.roomSize = 0.28f + 0.52f * sp;
                reverbParams.damping = 0.62f - 0.14f * sp;
                reverbParams.wetLevel = 1.0f;
                reverbParams.dryLevel = 0.0f;
                reverbParams.width = 0.85f + 0.15f * sp;
                reverb.setParameters(reverbParams);
                lastSpaceVal = sp;
            }
        }

        // Sample-by-sample core DSP for this sub-block
        for (int i = 0; i < blockLen; ++i)
        {
            const int sIdx = pos + i;

            // Advance all parameter smoothers per sample
            const float vBrighter = smoothed[static_cast<int>(Intention::Brighter)].getNextValue();
            const float vWider    = smoothed[static_cast<int>(Intention::Wider)].getNextValue();
            const float vWarmer   = smoothed[static_cast<int>(Intention::Warmer)].getNextValue();
            const float vPunchier = smoothed[static_cast<int>(Intention::Punchier)].getNextValue();
            const float vFuller   = smoothed[static_cast<int>(Intention::Fuller)].getNextValue();
            const float vSmoother = smoothed[static_cast<int>(Intention::Smoother)].getNextValue();
            const float vCleaner  = smoothed[static_cast<int>(Intention::Cleaner)].getNextValue();
            const float vDeeper   = smoothed[static_cast<int>(Intention::Deeper)].getNextValue();
            const float vPresence = smoothed[static_cast<int>(Intention::MorePresence)].getNextValue();
            const float vTighter  = smoothed[static_cast<int>(Intention::Tighter)].getNextValue();

            float s[kMaxChannels] = { 0.0f, 0.0f };
            for (int ch = 0; ch < numCh; ++ch)
                s[ch] = buffer.getSample(ch, sIdx);

            //------------------------------------------------------------------
            // Per-channel stages 1..9
            //------------------------------------------------------------------
            for (int ch = 0; ch < numCh; ++ch)
            {
                auto& st = chState[ch];
                float x = s[ch];

                // 1. CLEANER: rumble HPF blend + low-mid mud cleanup
                if (vCleaner > 1e-5f)
                {
                    const float hp = st.cleanerHpf.process(x);
                    x = x + vCleaner * (hp - x);
                    x = st.cleanerMud.process(x);
                    x = st.cleanerBox.process(x);
                    x *= (1.0f + 0.06f * vCleaner); // gentle level balance
                }

                // 2. TIGHTER: sustain overhang tightening + controlled bus glue
                if (vTighter > 1e-5f)
                {
                    // Subtle sub-tightening blend
                    const float tightHp = st.tighterHpf.process(x);
                    x = x + (0.45f * vTighter) * (tightHp - x);

                    const float ax = std::abs(x);
                    const float cFast = (ax > st.tightFastEnv) ? coeffTightFastAtk : coeffTightFastRel;
                    st.tightFastEnv = cFast * st.tightFastEnv + (1.0f - cFast) * ax;

                    const float cSlow = (ax > st.tightSlowEnv) ? coeffTightSlowAtk : coeffTightSlowRel;
                    st.tightSlowEnv = cSlow * st.tightSlowEnv + (1.0f - cSlow) * ax;

                    // When slow tail exceeds fast envelope (decay/overhang), gently tighten tail
                    const float tailRatio = (st.tightSlowEnv > 1e-5f)
                        ? std::max(0.0f, (st.tightSlowEnv - st.tightFastEnv) / (st.tightSlowEnv + 0.02f))
                        : 0.0f;
                    const float tailGain = 1.0f - (0.42f * vTighter * std::min(1.0f, tailRatio * 1.8f));

                    // Gentle glue compression to keep peaks controlled without squashing life
                    const float cComp = (ax > st.tightCompEnv) ? coeffTightCompAtk : coeffTightCompRel;
                    st.tightCompEnv = cComp * st.tightCompEnv + (1.0f - cComp) * ax;
                    const float thresh = 0.38f - 0.22f * vTighter;
                    float compGain = 1.0f;
                    if (st.tightCompEnv > thresh)
                    {
                        const float over = st.tightCompEnv / std::max(1e-4f, thresh);
                        const float ratio = 1.0f + 1.8f * vTighter; // up to ~2.8:1
                        compGain = std::pow(over, (1.0f / ratio) - 1.0f);
                    }

                    x *= tailGain * compGain;
                }

                // 3. PUNCHIER: dual-envelope transient shaper + 100 Hz punch bell
                if (vPunchier > 1e-5f)
                {
                    const float ax = std::abs(x);
                    const float cFast = (ax > st.punchFastEnv) ? coeffPunchFastAtk : coeffPunchFastRel;
                    st.punchFastEnv = cFast * st.punchFastEnv + (1.0f - cFast) * ax;

                    const float cSlow = (ax > st.punchSlowEnv) ? coeffPunchSlowAtk : coeffPunchSlowRel;
                    st.punchSlowEnv = cSlow * st.punchSlowEnv + (1.0f - cSlow) * ax;

                    // Positive transient delta boosts initial impact
                    const float diff = std::max(0.0f, st.punchFastEnv - st.punchSlowEnv);
                    const float normDelta = diff / (st.punchSlowEnv + 0.03f);
                    const float boostDb = 7.5f * vPunchier * std::min(1.0f, normDelta * 2.2f);
                    x *= dbToGain(boostDb);

                    x = st.punchBell.process(x);
                }

                // 4. DEEPER: controlled low shelf + warm sub-harmonic weight + 28 Hz guard
                if (vDeeper > 1e-5f)
                {
                    const float shelved = st.deeperShelf.process(x);
                    const float lowBand = st.deeperSubLpf.process(x);
                    const float lowSat = fastTanh(lowBand * (1.0f + 1.8f * vDeeper)) - lowBand;
                    float deepOut = shelved + lowSat * (0.22f * vDeeper);
                    const float guarded = st.deeperSubHpf.process(deepOut);
                    x = deepOut + vDeeper * (guarded - deepOut);
                }

                // 5. FULLER: warm low-mid body + mud-guard + subtle body saturation
                if (vFuller > 1e-5f)
                {
                    const float body = st.fullerBody.process(x);
                    const float cleanBody = st.fullerMudGuard.process(body);
                    const float lowMid = st.fullerSatLpf.process(x);
                    const float satBody = fastTanh(lowMid * 1.6f) * 0.65f;
                    x = cleanBody + (0.14f * vFuller) * (satBody - lowMid);
                }

                // 6. WARMER: parallel asymmetric analog saturation + warm tonal tilt
                if (vWarmer > 1e-5f)
                {
                    const float drive = 1.0f + 2.8f * vWarmer;
                    const float asym = x + 0.12f * vWarmer * x * x;
                    const float sat = st.warmerDcBlock.process(fastTanh(asym * drive) / std::tanh(drive));
                    const float wet = 0.48f * vWarmer;
                    x = x * (1.0f - wet) + sat * wet;
                    x = st.warmerWarmBell.process(x);
                    x = st.warmerHighSilk.process(x);
                }

                // 7. SMOOTHER: frequency-dependent dynamic de-harshing + static silk
                if (vSmoother > 1e-5f)
                {
                    const float harsh = std::abs(st.smootherDetectBp.process(x));
                    const float cSm = (harsh > st.smootherEnv) ? coeffSmoothAtk : coeffSmoothRel;
                    st.smootherEnv = cSm * st.smootherEnv + (1.0f - cSm) * harsh;

                    x = st.smootherDynCut.process(x);
                    x = st.smootherStaticSilk.process(x);
                }

                // 8. MORE PRESENCE: midrange forward focus + subtle upward presence band
                if (vPresence > 1e-5f)
                {
                    const float midBand = st.presenceBandBp.process(x);
                    const float am = std::abs(midBand);
                    const float cPr = (am > st.presenceEnv) ? coeffPresenceAtk : coeffPresenceRel;
                    st.presenceEnv = cPr * st.presenceEnv + (1.0f - cPr) * am;

                    // Gentle upward compression on presence band (lifts quiet detail forward)
                    const float upGain = juce::jlimit(1.0f, 2.2f, 0.18f / (st.presenceEnv + 0.08f));
                    const float liftedMid = fastTanh(midBand * upGain * 0.85f);

                    x = st.presenceMainBell.process(x);
                    x = st.presenceArticBell.process(x);
                    x += (0.20f * vPresence) * liftedMid;
                }

                // 9. BRIGHTER: top-end shelf + subtle air shimmer + anti-harsh guard
                if (vBrighter > 1e-5f)
                {
                    const float airBand = st.brighterAirHpf.process(x);
                    const float shimmer = fastTanh(airBand * 1.9f) - airBand * 0.7f;
                    x = st.brighterShelf.process(x) + (0.14f * vBrighter) * shimmer;
                    const float guarded = st.brighterGuardLpf.process(x);
                    x = x + (0.35f * vBrighter) * (guarded - x);
                }

                s[ch] = x;
            }

            //------------------------------------------------------------------
            // 10. WIDER: Stereo-only M/S width + mono-safe high-mid decorrelator
            //------------------------------------------------------------------
            if (numCh == 2 && vWider > 1e-5f)
            {
                const float mid = 0.5f * (s[0] + s[1]);
                const float side = 0.5f * (s[0] - s[1]);

                // Keep bass (< 180 Hz) mono-focused; boost Side highs/mids cleanly
                const float sideHigh = chState[0].widerSideHpf.process(side);
                const float sideLow = side - sideHigh;
                const float sideGain = 1.0f + 0.95f * vWider; // up to ~+5.8 dB Side
                float newSide = sideLow + sideHigh * sideGain;

                // Subtle mono-compatible micro-widener (decorrelated Mid injected into Side)
                // Because it's added to Side (+L, -R), it sums to EXACT zero in mono!
                float dec = chState[0].widerDecorrelateHpf.process(mid);
                dec = chState[0].widerDecorrelateAp1.process(dec);
                dec = chState[0].widerDecorrelateAp2.process(dec);
                newSide += (0.16f * vWider) * dec;

                // Gentle center preservation compensation
                const float midComp = 1.0f - 0.04f * vWider;
                s[0] = mid * midComp + newSide;
                s[1] = mid * midComp - newSide;
            }

            //------------------------------------------------------------------
            // 11. MORE SPACE: prepare pre-delayed filtered send into reverbBuffer
            //------------------------------------------------------------------
            if (spaceActive && reverbBuffer.getNumSamples() >= numSamples)
            {
                for (int ch = 0; ch < kMaxChannels; ++ch)
                {
                    const float inSample = (ch < numCh) ? s[ch] : s[0];
                    float send = chState[ch].spaceSendHpf.process(inSample);
                    send = chState[ch].spaceSendLpf.process(send);

                    auto& delayLine = preDelayBuf[ch];
                    const float delayed = delayLine[static_cast<size_t>(preDelayWritePos)];
                    delayLine[static_cast<size_t>(preDelayWritePos)] = send;

                    reverbBuffer.setSample(ch, sIdx, delayed);
                }
                if (++preDelayWritePos >= preDelayLength)
                    preDelayWritePos = 0;
            }

            // Store intermediate result before reverb mix + final LOUDER/limiter stage
            for (int ch = 0; ch < numCh; ++ch)
                buffer.setSample(ch, sIdx, s[ch]);
        }

        pos += blockLen;
    }

    //--------------------------------------------------------------------------
    // 11b. Process stereo reverb block and blend wet signal (per-sample smooth)
    //--------------------------------------------------------------------------
    auto& spaceSmoother = smoothed[static_cast<int>(Intention::MoreSpace)];
    if (spaceActive && reverbBuffer.getNumSamples() >= numSamples)
    {
        auto revBlock = juce::dsp::AudioBlock<float>(reverbBuffer).getSubBlock(0, static_cast<size_t>(numSamples));
        juce::dsp::ProcessContextReplacing<float> revCtx(revBlock);
        reverb.process(revCtx);

        for (int i = 0; i < numSamples; ++i)
        {
            const float wetGain = 0.38f * spaceSmoother.getNextValue();
            for (int ch = 0; ch < numCh; ++ch)
                buffer.setSample(ch, i, buffer.getSample(ch, i) + reverbBuffer.getSample(ch, i) * wetGain);
        }
    }
    else
    {
        spaceSmoother.skip(numSamples);
    }

    //--------------------------------------------------------------------------
    // 12. LOUDER + Peak Protection + Click-free Bypass Crossfade (per-sample smooth)
    //--------------------------------------------------------------------------
    auto& louderSmoother = smoothed[static_cast<int>(Intention::Louder)];

    for (int i = 0; i < numSamples; ++i)
    {
        const float vLouder = louderSmoother.getNextValue();
        const float driveGain = (vLouder > 1e-5f) ? dbToGain(9.0f * vLouder) : 1.0f;
        const float ceiling = (vLouder > 1e-5f) ? 0.966f : 0.983f;

        float peak = 0.0f;
        float sample[kMaxChannels] = { 0.0f, 0.0f };

        for (int ch = 0; ch < numCh; ++ch)
        {
            float x = sanitize(buffer.getSample(ch, i));

            if (vLouder > 1e-5f)
            {
                x *= driveGain;
                // Gentle soft-knee saturator above 0.72 before peak limiter
                const float ax = std::abs(x);
                if (ax > 0.72f)
                {
                    const float sign = (x >= 0.0f) ? 1.0f : -1.0f;
                    const float excess = (ax - 0.72f) / 0.28f;
                    x = sign * (0.72f + 0.28f * fastTanh(excess));
                }
            }

            sample[ch] = x;
            peak = std::max(peak, std::abs(x));
        }

        // Stereo-linked smooth peak limiter
        const float targetGain = (peak > ceiling) ? (ceiling / peak) : 1.0f;
        const float cLim = (targetGain < limiterGain) ? coeffLimitAtk : coeffLimitRel;
        limiterGain = cLim * limiterGain + (1.0f - cLim) * targetGain;

        const float bp = bypassSmooth.getNextValue();

        for (int ch = 0; ch < numCh; ++ch)
        {
            float out = sample[ch] * limiterGain;
            // Final hard safety clamp to guarantee no > 0 dBFS overs
            out = juce::jlimit(-0.995f, 0.995f, sanitize(out));

            if (needDry && dryBuffer.getNumSamples() >= numSamples)
            {
                const float dry = dryBuffer.getSample(ch, i);
                out = out * (1.0f - bp) + dry * bp;
            }

            buffer.setSample(ch, i, out);
        }
    }
}

} // namespace makeit
