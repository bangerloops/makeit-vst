#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cmath>
#include <iostream>
#include <iomanip>
#include <vector>
#include <string>

namespace
{
constexpr double kTwoPi = 6.28318530717958647692;

float calcRms(const juce::AudioBuffer<float>& buf, int startSample = 0, int numSamples = -1)
{
    if (numSamples < 0)
        numSamples = buf.getNumSamples() - startSample;
    double sumSq = 0.0;
    const int chCount = buf.getNumChannels();
    for (int ch = 0; ch < chCount; ++ch)
    {
        const float* p = buf.getReadPointer(ch);
        for (int i = startSample; i < startSample + numSamples; ++i)
            sumSq += static_cast<double>(p[i]) * static_cast<double>(p[i]);
    }
    return static_cast<float>(std::sqrt(sumSq / std::max(1, chCount * numSamples)));
}

float calcPeak(const juce::AudioBuffer<float>& buf, int startSample = 0, int numSamples = -1)
{
    if (numSamples < 0)
        numSamples = buf.getNumSamples() - startSample;
    float peak = 0.0f;
    for (int ch = 0; ch < buf.getNumChannels(); ++ch)
    {
        const float* p = buf.getReadPointer(ch);
        for (int i = startSample; i < startSample + numSamples; ++i)
            peak = std::max(peak, std::abs(p[i]));
    }
    return peak;
}

bool allFinite(const juce::AudioBuffer<float>& buf)
{
    for (int ch = 0; ch < buf.getNumChannels(); ++ch)
    {
        const float* p = buf.getReadPointer(ch);
        for (int i = 0; i < buf.getNumSamples(); ++i)
            if (!std::isfinite(p[i]))
                return false;
    }
    return true;
}

void setParam(MakeitAudioProcessor& proc, const char* paramId, float value)
{
    if (auto* p = proc.getAPVTS().getParameter(paramId))
        p->setValueNotifyingHost(p->convertTo0to1(value));
}

void processInBlocks(MakeitAudioProcessor& proc, juce::AudioBuffer<float>& buf, int blockSize = 256)
{
    juce::MidiBuffer midi;
    const int total = buf.getNumSamples();
    const int chCount = buf.getNumChannels();
    juce::AudioBuffer<float> block(chCount, blockSize);

    for (int pos = 0; pos < total; pos += blockSize)
    {
        const int len = std::min(blockSize, total - pos);
        block.setSize(chCount, len, false, false, true);
        for (int ch = 0; ch < chCount; ++ch)
            block.copyFrom(ch, 0, buf, ch, pos, len);

        proc.processBlock(block, midi);

        for (int ch = 0; ch < chCount; ++ch)
            buf.copyFrom(ch, pos, block, ch, 0, len);
    }
}

juce::AudioBuffer<float> makeSine(double sr, int samples, double freqHz, float amp, int channels = 2, double phaseOffsetR = 0.0)
{
    juce::AudioBuffer<float> buf(channels, samples);
    for (int i = 0; i < samples; ++i)
    {
        const double ph = kTwoPi * freqHz * static_cast<double>(i) / sr;
        buf.setSample(0, i, amp * static_cast<float>(std::sin(ph)));
        if (channels > 1)
            buf.setSample(1, i, amp * static_cast<float>(std::sin(ph + phaseOffsetR)));
    }
    return buf;
}

// Measures energy at targetFreq using Goertzel/DFT projection
float measureFreqMagnitude(const juce::AudioBuffer<float>& buf, double sr, double freqHz, int startSample, int numSamples)
{
    double re = 0.0, im = 0.0;
    const float* p = buf.getReadPointer(0);
    for (int i = 0; i < numSamples; ++i)
    {
        const double ang = kTwoPi * freqHz * static_cast<double>(i) / sr;
        const double s = static_cast<double>(p[startSample + i]);
        re += s * std::cos(ang);
        im += s * std::sin(ang);
    }
    return static_cast<float>(2.0 * std::sqrt(re * re + im * im) / static_cast<double>(numSamples));
}

int gFailures = 0;
void check(bool condition, const std::string& label, const std::string& detail = "")
{
    if (condition)
    {
        std::cout << "[PASS] " << label;
        if (!detail.empty()) std::cout << " (" << detail << ")";
        std::cout << "\n";
    }
    else
    {
        ++gFailures;
        std::cerr << "[FAIL] " << label;
        if (!detail.empty()) std::cerr << " (" << detail << ")";
        std::cerr << "\n";
    }
}

} // namespace

int runPromoAssetGenerator()
{
    juce::File promoDir = juce::File::getCurrentWorkingDirectory().getChildFile("promo");
    promoDir.createDirectory();

    constexpr double sr = 48000.0;
    constexpr int totalSecs = 30;
    constexpr int totalSamples = static_cast<int>(sr * totalSecs);
    constexpr int blockSize = 256;

    // 1. Synthesize a crisp 120 BPM musical track (kick, snare/clap, hi-hat, warm chord pad, sub bass, pluck)
    juce::AudioBuffer<float> music(2, totalSamples);
    music.clear();

    const double bpm = 120.0;
    const double beatSec = 60.0 / bpm; // 0.5 s per beat
    const double barSec = beatSec * 4.0; // 2.0 s per bar

    // 4-bar chord progression (Am9 -> Fmaj7 -> Cmaj9 -> G6)
    const double chords[4][4] = {
        { 220.00, 261.63, 329.63, 392.00 }, // Am7
        { 174.61, 220.00, 261.63, 329.63 }, // Fmaj7
        { 130.81, 196.00, 246.94, 293.66 }, // Cmaj9
        { 196.00, 246.94, 293.66, 329.63 }  // G6
    };
    const double bassRoots[4] = { 55.00, 43.65, 65.41, 49.00 };

    uint32_t rng = 0x12345678u;
    auto nextNoise = [&rng]() -> float
    {
        rng = rng * 1664525u + 1013904223u;
        return (static_cast<float>(rng >> 8) / static_cast<float>(1 << 24)) * 2.0f - 1.0f;
    };

    for (int i = 0; i < totalSamples; ++i)
    {
        const double t = static_cast<double>(i) / sr;
        const int barIdx = static_cast<int>(t / barSec) % 4;
        const double beatPos = std::fmod(t, beatSec);
        const int beatInBar = static_cast<int>(std::fmod(t, barSec) / beatSec);
        const double eighthPos = std::fmod(t, beatSec * 0.5);

        // Warm chord synth pad (slightly stereo detuned)
        float padL = 0.0f, padR = 0.0f;
        const float sidechain = static_cast<float>(1.0 - 0.55 * std::exp(-beatPos / 0.11));
        for (int n = 0; n < 4; ++n)
        {
            const double f = chords[barIdx][n];
            padL += static_cast<float>(std::sin(kTwoPi * (f * 0.9992) * t) + 0.25 * std::sin(kTwoPi * (f * 2.0) * t));
            padR += static_cast<float>(std::sin(kTwoPi * (f * 1.0008) * t) + 0.25 * std::sin(kTwoPi * (f * 2.0) * t));
        }
        padL *= 0.055f * sidechain;
        padR *= 0.055f * sidechain;

        // Melodic pluck on 8th notes
        const int step8 = static_cast<int>(std::fmod(t, barSec) / (beatSec * 0.5));
        const double pluckF = chords[barIdx][step8 % 4] * 2.0;
        const float pluckEnv = static_cast<float>(std::exp(-eighthPos / 0.085));
        const float pluck = 0.075f * pluckEnv * static_cast<float>(std::sin(kTwoPi * pluckF * t) + 0.35 * std::sin(kTwoPi * pluckF * 2.0 * t));
        const float pluckPan = (step8 % 2 == 0) ? 0.65f : 0.35f;

        // Deep sub bass
        const double bassF = bassRoots[barIdx];
        const float bass = 0.14f * sidechain * static_cast<float>(std::sin(kTwoPi * bassF * t) + 0.3 * std::sin(kTwoPi * bassF * 2.0 * t));

        // Punchy kick on beats 0, 1, 2, 3 (starts at t >= 2.0s)
        float kick = 0.0f;
        if (t >= 2.0 && t < 28.5)
        {
            const float kEnv = static_cast<float>(std::exp(-beatPos / 0.14));
            const double kFreq = 48.0 + 110.0 * std::exp(-beatPos / 0.028);
            kick = 0.32f * kEnv * static_cast<float>(std::sin(kTwoPi * kFreq * beatPos));
        }

        // Snare/clap on beats 1 & 3 (starts at t >= 4.0s)
        float snare = 0.0f;
        if (t >= 4.0 && t < 28.0 && (beatInBar == 1 || beatInBar == 3))
        {
            const float sEnv = static_cast<float>(std::exp(-beatPos / 0.075));
            snare = (0.14f * nextNoise() + 0.10f * static_cast<float>(std::sin(kTwoPi * 210.0 * beatPos))) * sEnv;
        }

        // Crisp hi-hat on offbeat 8ths (starts at t >= 4.0s)
        float hat = 0.0f;
        if (t >= 4.0 && t < 28.0 && (step8 % 2 == 1))
        {
            const float hEnv = static_cast<float>(std::exp(-eighthPos / 0.025));
            hat = 0.045f * hEnv * nextNoise();
        }

        // Smooth fade-in and fade-out
        float env = 1.0f;
        if (t < 0.4) env = static_cast<float>(t / 0.4);
        if (t > 28.5) env = static_cast<float>(std::max(0.0, (30.0 - t) / 1.5));

        music.setSample(0, i, env * (padL + pluck * pluckPan + bass + kick + snare + hat));
        music.setSample(1, i, env * (padR + pluck * (1.0f - pluckPan) + bass + kick + snare + hat));
    }

    // 2. Process through REAL MakeitAudioProcessor with automated promo timeline!
    // 0..13s: Moderate polish; 13..16.5s: BYPASSED (BEFORE); 16.5..25s: FULL MAKEIT ON (AFTER!); 25..30s: Warm + Wide outro
    MakeitAudioProcessor proc;
    proc.prepareToPlay(sr, blockSize);

    juce::MidiBuffer midi;
    juce::AudioBuffer<float> block(2, blockSize);

    for (int pos = 0; pos < totalSamples; pos += blockSize)
    {
        const double t = static_cast<double>(pos) / sr;
        const int len = std::min(blockSize, totalSamples - pos);

        if (t >= 13.0 && t < 16.5)
        {
            // BEFORE: Bypassed dry signal so viewer hears real difference!
            setParam(proc, makeit::kBypassParamId, 1.0f);
        }
        else if (t >= 16.5 && t < 25.0)
        {
            // AFTER: MAKEIT ON with rich Punchy + Brighter + Wider + Warmer + Louder + Space
            setParam(proc, makeit::kBypassParamId, 0.0f);
            setParam(proc, "brighter",      0.55f);
            setParam(proc, "wider",         0.65f);
            setParam(proc, "warmer",        0.45f);
            setParam(proc, "punchier",      0.65f);
            setParam(proc, "fuller",        0.35f);
            setParam(proc, "smoother",      0.20f);
            setParam(proc, "louder",        0.45f);
            setParam(proc, "cleaner",       0.35f);
            setParam(proc, "deeper",        0.45f);
            setParam(proc, "more_space",    0.22f);
            setParam(proc, "more_presence", 0.40f);
            setParam(proc, "tighter",       0.35f);
        }
        else
        {
            // Intro & Outro: Clean & Warm polish
            setParam(proc, makeit::kBypassParamId, 0.0f);
            setParam(proc, "brighter",      0.30f);
            setParam(proc, "wider",         0.35f);
            setParam(proc, "warmer",        0.30f);
            setParam(proc, "punchier",      0.30f);
            setParam(proc, "fuller",        0.20f);
            setParam(proc, "smoother",      0.15f);
            setParam(proc, "louder",        0.25f);
            setParam(proc, "cleaner",       0.25f);
            setParam(proc, "deeper",        0.25f);
            setParam(proc, "more_space",    0.18f);
            setParam(proc, "more_presence", 0.25f);
            setParam(proc, "tighter",       0.20f);
        }

        block.setSize(2, len, false, false, true);
        for (int ch = 0; ch < 2; ++ch)
            block.copyFrom(ch, 0, music, ch, pos, len);

        proc.processBlock(block, midi);

        for (int ch = 0; ch < 2; ++ch)
            music.copyFrom(ch, pos, block, ch, 0, len);
    }

    // Write 16-bit 48kHz stereo WAV
    juce::File wavFile = promoDir.getChildFile("promo_audio.wav");
    wavFile.deleteFile();
    juce::WavAudioFormat wavFormat;
    if (auto stream = std::unique_ptr<juce::FileOutputStream>(wavFile.createOutputStream()))
    {
        if (auto writer = std::unique_ptr<juce::AudioFormatWriter>(
                wavFormat.createWriterFor(stream.get(), sr, 2, 16, {}, 0)))
        {
            stream.release();
            writer->writeFromAudioSampleBuffer(music, 0, totalSamples);
        }
    }
    std::cout << "Wrote promo audio: " << wavFile.getFullPathName() << "\n";

    // 3. Render crisp native UI snapshots (Dark Mode, Bypassed, Active Presets, Light Mode)
    auto captureSnapshot = [&](const juce::String& fileName, bool darkMode, bool bypass, int presetIdx)
    {
        MakeitAudioProcessor p;
        p.prepareToPlay(sr, blockSize);
        p.setDarkMode(darkMode);
        if (presetIdx >= 0)
            p.loadFactoryPreset(presetIdx);
        else
            p.resetAllIntentions();
        setParam(p, makeit::kBypassParamId, bypass ? 1.0f : 0.0f);

        // Feed a short slice of our music so the live OLED waveform & meters are alive in the screenshot!
        juce::AudioBuffer<float> slice(2, 4096);
        for (int ch = 0; ch < 2; ++ch)
            slice.copyFrom(ch, 0, music, ch, static_cast<int>(sr * 17.2), 4096);
        processInBlocks(p, slice, blockSize);

        std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
        ed->setBounds(0, 0, 1040, 700);
        // Trigger telemetry refresh so OLED waveform & meters populate
        if (auto* makeitEd = dynamic_cast<MakeitAudioProcessorEditor*>(ed.get()))
            makeitEd->forceTelemetryRefresh();

        juce::Image img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.5f);
        juce::File outFile = promoDir.getChildFile(fileName);
        outFile.deleteFile();
        juce::PNGImageFormat png;
        if (auto fos = std::unique_ptr<juce::FileOutputStream>(outFile.createOutputStream()))
            png.writeImageToStream(img, *fos);
        std::cout << "Wrote UI snapshot: " << outFile.getFullPathName() << " (" << img.getWidth() << "x" << img.getHeight() << ")\n";
    };

    captureSnapshot("ui_dark_bypass.png", true,  true,  2); // Dark bypassed (BEFORE)
    captureSnapshot("ui_dark_punchy.png", true,  false, 2); // Dark Punchy (AFTER)
    captureSnapshot("ui_dark_wide.png",   true,  false, 3); // Dark Wide
    captureSnapshot("ui_dark_warm.png",   true,  false, 1); // Dark Warm
    captureSnapshot("ui_light_full.png",  false, false, 5); // Light Full

    return 0;
}

int runCinemaAudioGenerator()
{
    juce::File promoDir = juce::File::getCurrentWorkingDirectory().getChildFile("promo");
    promoDir.createDirectory();

    constexpr double sr = 48000.0;
    constexpr int fps = 30;
    constexpr double totalSecs = 20.0;
    constexpr int totalSamples = static_cast<int>(sr * totalSecs);
    constexpr int totalFrames = static_cast<int>(fps * totalSecs);
    constexpr int blockSize = 256;
    constexpr int kBars = 96;

    // 1. Synthesize moody, expensive 120 BPM studio soundtrack + sound design
    juce::AudioBuffer<float> music(2, totalSamples);
    music.clear();

    const double beatSec = 0.5; // 120 BPM
    const double barSec = 2.0;

    // Dark cinematic chord progression (Cm9 -> Abmaj7 -> Fm9 -> G7sus4)
    const double chords[4][4] = {
        { 130.81, 155.56, 196.00, 293.66 }, // Cm9
        { 103.83, 130.81, 155.56, 196.00 }, // Abmaj7
        { 174.61, 207.65, 261.63, 311.13 }, // Fm9
        { 196.00, 261.63, 293.66, 349.23 }  // G7sus4
    };
    const double bassRoots[4] = { 65.41, 51.91, 43.65, 49.00 };

    uint32_t rng = 0x51a7f319u;
    auto nextNoise = [&rng]() -> float
    {
        rng = rng * 1664525u + 1013904223u;
        return (static_cast<float>(rng >> 8) / static_cast<float>(1 << 24)) * 2.0f - 1.0f;
    };

    // Helper for spring-like smooth slider curves matching video animation
    auto smoothStep = [](double t, double t0, double t1) -> float
    {
        if (t <= t0) return 0.0f;
        if (t >= t1) return 1.0f;
        const double x = (t - t0) / (t1 - t0);
        return static_cast<float>(x * x * (3.0 - 2.0 * x));
    };

    float whooshLpL = 0.0f, whooshLpR = 0.0f;

    for (int i = 0; i < totalSamples; ++i)
    {
        const double t = static_cast<double>(i) / sr;
        const int barIdx = static_cast<int>(t / barSec) % 4;
        const double beatPos = std::fmod(t, beatSec);
        const int beatInBar = static_cast<int>(std::fmod(t, barSec) / beatSec);
        const double eighthPos = std::fmod(t, 0.25);
        const int step8 = static_cast<int>(std::fmod(t, barSec) / 0.25);

        float L = 0.0f, R = 0.0f;

        // 0.0s: Cinematic low sub hit on reveal
        if (t < 1.8)
        {
            const float env = static_cast<float>(std::exp(-t / 0.42));
            const double f = 34.0 + 48.0 * std::exp(-t / 0.09);
            const float sub = 0.44f * env * static_cast<float>(std::sin(kTwoPi * f * t));
            L += sub; R += sub;
        }

        // 2.0s: Low hardware emergence impact
        if (t >= 2.0 && t < 3.4)
        {
            const double dt = t - 2.0;
            const float env = static_cast<float>(std::exp(-dt / 0.28));
            const double f = 40.0 + 65.0 * std::exp(-dt / 0.045);
            const float imp = 0.36f * env * static_cast<float>(std::sin(kTwoPi * f * dt));
            L += imp; R += imp;
        }

        // Musical bed starts building at 3.5s, drops full at 4.0s, peaks 12-18s, decays 18-20s
        if (t >= 3.2)
        {
            const float bedIn = smoothStep(t, 3.2, 4.0);
            const float bedOut = (t > 17.8) ? static_cast<float>(std::exp(-(t - 17.8) / 0.75)) : 1.0f;
            const float peakLift = 1.0f + 0.22f * smoothStep(t, 12.0, 15.5);
            const float bedEnv = bedIn * bedOut * peakLift;

            const float sidechain = static_cast<float>(1.0 - 0.58 * std::exp(-beatPos / 0.12));

            // Lush analog chord pad
            float padL = 0.0f, padR = 0.0f;
            for (int n = 0; n < 4; ++n)
            {
                const double f = chords[barIdx][n];
                padL += static_cast<float>(std::sin(kTwoPi * (f * 0.9991) * t) + 0.28 * std::sin(kTwoPi * (f * 2.0) * t));
                padR += static_cast<float>(std::sin(kTwoPi * (f * 1.0009) * t) + 0.28 * std::sin(kTwoPi * (f * 2.0) * t));
            }
            padL *= 0.052f * sidechain;
            padR *= 0.052f * sidechain;

            // Deep bassline
            const double bf = bassRoots[barIdx];
            const float bass = 0.14f * sidechain * static_cast<float>(std::sin(kTwoPi * bf * t) + 0.28 * std::sin(kTwoPi * bf * 2.0 * t));

            // Crisp rhythmic synth pluck
            const double pf = chords[barIdx][step8 % 4] * 2.0;
            const float pEnv = static_cast<float>(std::exp(-eighthPos / 0.075));
            const float pluck = 0.068f * pEnv * static_cast<float>(std::sin(kTwoPi * pf * t) + 0.35 * std::sin(kTwoPi * pf * 2.0 * t));
            const float pan = (step8 % 2 == 0) ? 0.62f : 0.38f;

            // Drums from 4.0s to 17.9s
            float kick = 0.0f, snare = 0.0f, hat = 0.0f;
            if (t >= 4.0 && t < 17.95)
            {
                const float kEnv = static_cast<float>(std::exp(-beatPos / 0.135));
                const double kf = 46.0 + 115.0 * std::exp(-beatPos / 0.026);
                kick = 0.30f * kEnv * static_cast<float>(std::sin(kTwoPi * kf * beatPos));

                if (beatInBar == 1 || beatInBar == 3)
                {
                    const float sEnv = static_cast<float>(std::exp(-beatPos / 0.07));
                    snare = (0.13f * nextNoise() + 0.09f * static_cast<float>(std::sin(kTwoPi * 215.0 * beatPos))) * sEnv;
                }
                if (step8 % 2 == 1)
                {
                    const float hEnv = static_cast<float>(std::exp(-eighthPos / 0.022));
                    hat = 0.042f * hEnv * nextNoise();
                }
            }

            L += bedEnv * (padL + bass + pluck * pan + kick + snare + hat);
            R += bedEnv * (padR + bass + pluck * (1.0f - pan) + kick + snare + hat);
        }

        // Soft UI mechanical clicks at power-on (3.6s) and each slider engagement (6.1, 7.6, 9.2, 12.2s)
        for (double clickT : { 3.6, 6.1, 7.6, 9.2, 12.2 })
        {
            if (t >= clickT && t < clickT + 0.018)
            {
                const double dt = t - clickT;
                const float cEnv = static_cast<float>(std::exp(-dt / 0.0032));
                const float click = 0.22f * cEnv * static_cast<float>(std::sin(kTwoPi * 1950.0 * dt) + 0.5 * nextNoise());
                L += click; R += click;
            }
        }

        // Subtle silky filtered whooshes on slider transitions (6.0, 7.5, 9.1, 12.1, 15.0s)
        float whooshGain = 0.0f;
        for (double wT : { 6.0, 7.5, 9.1, 12.1, 15.0 })
        {
            const double dt = t - wT;
            if (dt >= 0.0 && dt < 0.55)
            {
                const double norm = dt / 0.55;
                whooshGain += static_cast<float>(std::sin(norm * juce::MathConstants<double>::pi)) * 0.065f;
            }
        }
        const float rawN = nextNoise();
        whooshLpL = 0.88f * whooshLpL + 0.12f * rawN;
        whooshLpR = 0.88f * whooshLpR + 0.12f * nextNoise();
        L += whooshLpL * whooshGain;
        R += whooshLpR * whooshGain;

        music.setSample(0, i, L);
        music.setSample(1, i, R);
    }

    // 2. Process through REAL MakeitAudioProcessor following the exact storyboard slider automation!
    MakeitAudioProcessor proc;
    proc.prepareToPlay(sr, blockSize);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> block(2, blockSize);

    for (int pos = 0; pos < totalSamples; pos += blockSize)
    {
        const double t = static_cast<double>(pos) / sr;
        const int len = std::min(blockSize, totalSamples - pos);

        const bool powered = (t >= 3.6);
        setParam(proc, makeit::kBypassParamId, powered ? 0.0f : 1.0f);
        setParam(proc, "cleaner",  0.38f * smoothStep(t, 6.1, 7.1));
        setParam(proc, "brighter", 0.58f * smoothStep(t, 7.6, 8.6));
        setParam(proc, "punchier", 0.72f * smoothStep(t, 9.2, 10.4));
        setParam(proc, "wider",    0.72f * smoothStep(t, 12.2, 13.4));
        setParam(proc, "louder",   0.32f * smoothStep(t, 9.5, 15.0));
        setParam(proc, "warmer",   0.25f * smoothStep(t, 6.5, 12.0));
        setParam(proc, "more_space", 0.20f * smoothStep(t, 12.5, 14.5));

        block.setSize(2, len, false, false, true);
        for (int ch = 0; ch < 2; ++ch)
            block.copyFrom(ch, 0, music, ch, pos, len);

        proc.processBlock(block, midi);

        for (int ch = 0; ch < 2; ++ch)
            music.copyFrom(ch, pos, block, ch, 0, len);
    }

    // 3. Write 20s stereo 48kHz WAV
    juce::File wavFile = promoDir.getChildFile("cinema_audio.wav");
    wavFile.deleteFile();
    juce::WavAudioFormat wavFormat;
    if (auto stream = std::unique_ptr<juce::FileOutputStream>(wavFile.createOutputStream()))
    {
        if (auto writer = std::unique_ptr<juce::AudioFormatWriter>(
                wavFormat.createWriterFor(stream.get(), sr, 2, 16, {}, 0)))
        {
            stream.release();
            writer->writeFromAudioSampleBuffer(music, 0, totalSamples);
        }
    }

    // 4. Compute per-frame 96-bar audio-reactive envelope + L/R peak dB for Python compositor
    // Layout per frame (float32): [96 bars, inDb, outDb, outNormL, outNormR] = 100 floats
    std::vector<float> telemetry(static_cast<size_t>(totalFrames * 100), 0.0f);
    const int samplesPerFrame = totalSamples / totalFrames;
    std::array<float, kBars> smoothBars {};
    smoothBars.fill(0.0f);

    for (int f = 0; f < totalFrames; ++f)
    {
        const int s0 = f * samplesPerFrame;
        const int s1 = std::min(totalSamples, s0 + samplesPerFrame);
        const int n = std::max(1, s1 - s0);

        float pkL = 0.0f, pkR = 0.0f;
        for (int i = s0; i < s1; ++i)
        {
            pkL = std::max(pkL, std::abs(music.getSample(0, i)));
            pkR = std::max(pkR, std::abs(music.getSample(1, i)));
        }

        const int stride = std::max(1, n / kBars);
        for (int b = 0; b < kBars; ++b)
        {
            float p = 0.0f;
            const int b0 = s0 + (b * n) / kBars;
            for (int k = 0; k < stride && b0 + k < s1; ++k)
                p = std::max(p, 0.5f * (std::abs(music.getSample(0, b0 + k)) + std::abs(music.getSample(1, b0 + k))));
            const float target = juce::jlimit(0.0f, 1.0f, p * 1.45f);
            smoothBars[static_cast<size_t>(b)] = (target > smoothBars[static_cast<size_t>(b)])
                ? (smoothBars[static_cast<size_t>(b)] * 0.28f + target * 0.72f)
                : (smoothBars[static_cast<size_t>(b)] * 0.76f);
            telemetry[static_cast<size_t>(f * 100 + b)] = smoothBars[static_cast<size_t>(b)];
        }

        const float pk = std::max(pkL, pkR);
        const float outDb = (pk > 1e-5f) ? (20.0f * std::log10(pk)) : -60.0f;
        const float inDb = std::max(-60.0f, outDb - 1.2f);
        auto toNorm = [](float lin) { return (lin <= 1e-5f) ? 0.0f : juce::jlimit(0.0f, 1.0f, (20.0f * std::log10(lin) + 54.0f) / 54.0f); };

        telemetry[static_cast<size_t>(f * 100 + 96)] = inDb;
        telemetry[static_cast<size_t>(f * 100 + 97)] = outDb;
        telemetry[static_cast<size_t>(f * 100 + 98)] = toNorm(pkL);
        telemetry[static_cast<size_t>(f * 100 + 99)] = toNorm(pkR);
    }

    juce::File binFile = promoDir.getChildFile("cinema_telemetry.bin");
    binFile.replaceWithData(telemetry.data(), telemetry.size() * sizeof(float));

    // Also render a clean 0%-all-off Dark Mode faceplate snapshot (1000x620 @ 1.5x = 1500x930) as the pristine hardware base!
    {
        MakeitAudioProcessor p;
        p.prepareToPlay(sr, blockSize);
        p.setDarkMode(true);
        p.resetAllIntentions();
        setParam(p, makeit::kBypassParamId, 1.0f);
        std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
        ed->setBounds(0, 0, 1000, 620);
        if (auto* me = dynamic_cast<MakeitAudioProcessorEditor*>(ed.get()))
            me->forceTelemetryRefresh();
        juce::Image img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.5f);
        juce::File outFile = promoDir.getChildFile("cinema_base_off.png");
        outFile.deleteFile();
        juce::PNGImageFormat png;
        if (auto fos = std::unique_ptr<juce::FileOutputStream>(outFile.createOutputStream()))
            png.writeImageToStream(img, *fos);
    }

    std::cout << "Cinema audio, telemetry & base faceplate generated!\n";
    return 0;
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    for (int i = 1; i < argc; ++i)
    {
        if (std::string(argv[i]) == "--promo")
            return runPromoAssetGenerator();
        if (std::string(argv[i]) == "--cinema")
            return runCinemaAudioGenerator();
    }

    constexpr double sr = 48000.0;
    constexpr int blockSize = 256;
    constexpr int testLen = 24000; // 0.5 s
    constexpr int settle = 4800;   // skip first 100 ms smoother settle

    auto makeReadyProc = [](int ch = 2, double sampleRate = 48000.0, int blk = 256)
    {
        auto proc = std::make_unique<MakeitAudioProcessor>();
        auto layout = proc->getBusesLayout();
        layout.inputBuses.getReference(0) = (ch == 1) ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
        layout.outputBuses.getReference(0) = (ch == 1) ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
        proc->setBusesLayout(layout);
        proc->prepareToPlay(sampleRate, blk);
        return proc;
    };

    std::cout << "=== MAKEIT DSP & Functional Verification ===\n";

    // 1. Zero position transparent pass-through
    {
        auto proc = makeReadyProc();
        auto dry = makeSine(sr, testLen, 1000.0, 0.5f, 2);
        auto wet = dry;
        processInBlocks(*proc, wet, blockSize);

        float maxDiff = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < testLen; ++i)
                maxDiff = std::max(maxDiff, std::abs(wet.getSample(ch, i) - dry.getSample(ch, i)));

        check(maxDiff < 1e-6f, "All-zero transparent pass-through", "maxDiff=" + std::to_string(maxDiff));
    }

    // 2. Global bypass test
    {
        auto proc = makeReadyProc();
        setParam(*proc, "brighter", 1.0f);
        setParam(*proc, "louder", 1.0f);
        setParam(*proc, "more_space", 1.0f);
        setParam(*proc, makeit::kBypassParamId, 1.0f);

        auto dry = makeSine(sr, testLen, 1000.0, 0.4f, 2);
        auto wet = dry;
        processInBlocks(*proc, wet, blockSize);

        float maxDiff = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = settle; i < testLen; ++i)
                maxDiff = std::max(maxDiff, std::abs(wet.getSample(ch, i) - dry.getSample(ch, i)));

        check(maxDiff < 1e-5f, "Global bypass pass-through", "maxDiff=" + std::to_string(maxDiff));
    }

    // 3. BRIGHTER: increases 10 kHz level significantly
    {
        auto proc = makeReadyProc();
        setParam(*proc, "brighter", 0.8f);
        auto buf = makeSine(sr, testLen, 10000.0, 0.25f, 2);
        const float dryRms = calcRms(buf, settle);
        processInBlocks(*proc, buf, blockSize);
        const float wetRms = calcRms(buf, settle);
        const float db = 20.0f * std::log10(wetRms / dryRms);
        check(db > 2.5f && allFinite(buf), "BRIGHTER boosts 10 kHz", "+" + std::to_string(db) + " dB");
    }

    // 4. WIDER: increases stereo Side energy & safe on Mono
    {
        auto proc = makeReadyProc(2);
        setParam(*proc, "wider", 0.9f);
        auto buf = makeSine(sr, testLen, 1000.0, 0.3f, 2, 0.4); // narrow stereo
        auto calcSideRms = [&](const juce::AudioBuffer<float>& b)
        {
            double s = 0.0;
            for (int i = settle; i < testLen; ++i)
            {
                const double side = 0.5 * (b.getSample(0, i) - b.getSample(1, i));
                s += side * side;
            }
            return static_cast<float>(std::sqrt(s / (testLen - settle)));
        };
        const float drySide = calcSideRms(buf);
        processInBlocks(*proc, buf, blockSize);
        const float wetSide = calcSideRms(buf);
        const float db = 20.0f * std::log10(wetSide / std::max(1e-6f, drySide));
        check(db > 3.0f && allFinite(buf), "WIDER increases stereo Side", "+" + std::to_string(db) + " dB");

        // Mono safety
        auto monoProc = makeReadyProc(1);
        setParam(*monoProc, "wider", 1.0f);
        auto monoDry = makeSine(sr, testLen, 1000.0, 0.3f, 1);
        auto monoWet = monoDry;
        processInBlocks(*monoProc, monoWet, blockSize);
        float maxDiff = 0.0f;
        for (int i = settle; i < testLen; ++i)
            maxDiff = std::max(maxDiff, std::abs(monoWet.getSample(0, i) - monoDry.getSample(0, i)));
        check(maxDiff < 1e-5f, "WIDER mono-safe pass-through", "maxDiff=" + std::to_string(maxDiff));
    }

    // 5. WARMER: adds 2nd & 3rd harmonics to a clean 440 Hz sine
    {
        auto proc = makeReadyProc();
        setParam(*proc, "warmer", 0.85f);
        auto buf = makeSine(sr, testLen, 440.0, 0.35f, 2);
        processInBlocks(*proc, buf, blockSize);
        const float h1 = measureFreqMagnitude(buf, sr, 440.0, settle, 12000);
        const float h2 = measureFreqMagnitude(buf, sr, 880.0, settle, 12000);
        const float h3 = measureFreqMagnitude(buf, sr, 1320.0, settle, 12000);
        const float thdPct = 100.0f * std::sqrt(h2 * h2 + h3 * h3) / std::max(1e-6f, h1);
        check(thdPct > 0.5f && thdPct < 20.0f && allFinite(buf), "WARMER adds musical harmonics", "THD=" + std::to_string(thdPct) + "%");
    }

    // 6. PUNCHIER: increases transient attack peak on percussive bursts
    {
        auto proc = makeReadyProc();
        setParam(*proc, "punchier", 0.85f);
        juce::AudioBuffer<float> buf(2, testLen);
        buf.clear();
        // Create 3 bursts with fast attack & 80ms decay
        for (int burst : { 4800, 12000, 18000 })
        {
            for (int i = 0; i < 4000 && burst + i < testLen; ++i)
            {
                const float env = std::exp(-static_cast<float>(i) / 1400.0f);
                const float v = 0.3f * env * std::sin(static_cast<float>(kTwoPi * 120.0 * i / sr));
                buf.setSample(0, burst + i, v);
                buf.setSample(1, burst + i, v);
            }
        }
        const float dryPeak = calcPeak(buf, 11800, 1200);
        processInBlocks(*proc, buf, blockSize);
        const float wetPeak = calcPeak(buf, 11800, 1200);
        const float db = 20.0f * std::log10(wetPeak / std::max(1e-6f, dryPeak));
        check(db > 1.5f && allFinite(buf), "PUNCHIER boosts transient impact", "+" + std::to_string(db) + " dB");
    }

    // 7. FULLER: boosts 185 Hz body
    {
        auto proc = makeReadyProc();
        setParam(*proc, "fuller", 0.85f);
        auto buf = makeSine(sr, testLen, 185.0, 0.25f, 2);
        const float dryRms = calcRms(buf, settle);
        processInBlocks(*proc, buf, blockSize);
        const float wetRms = calcRms(buf, settle);
        const float db = 20.0f * std::log10(wetRms / dryRms);
        check(db > 2.0f && allFinite(buf), "FULLER boosts 185 Hz body", "+" + std::to_string(db) + " dB");
    }

    // 8. SMOOTHER: attenuates harsh 3.8 kHz peak
    {
        auto proc = makeReadyProc();
        setParam(*proc, "smoother", 0.85f);
        auto buf = makeSine(sr, testLen, 3800.0, 0.45f, 2);
        const float dryRms = calcRms(buf, settle);
        processInBlocks(*proc, buf, blockSize);
        const float wetRms = calcRms(buf, settle);
        const float db = 20.0f * std::log10(wetRms / dryRms);
        check(db < -2.0f && allFinite(buf), "SMOOTHER tames harsh 3.8 kHz", std::to_string(db) + " dB");
    }

    // 9. LOUDER: increases perceived loudness and protects ceiling
    {
        auto proc = makeReadyProc();
        setParam(*proc, "louder", 0.9f);
        auto buf = makeSine(sr, testLen, 440.0, 0.15f, 2);
        const float dryRms = calcRms(buf, settle);
        processInBlocks(*proc, buf, blockSize);
        const float wetRms = calcRms(buf, settle);
        const float wetPeak = calcPeak(buf, settle);
        const float db = 20.0f * std::log10(wetRms / dryRms);
        check(db > 5.0f && wetPeak <= 0.996f && allFinite(buf),
              "LOUDER increases loudness safely", "+" + std::to_string(db) + " dB, peak=" + std::to_string(wetPeak));
    }

    // 10. CLEANER: attenuates 260 Hz mud
    {
        auto proc = makeReadyProc();
        setParam(*proc, "cleaner", 0.85f);
        auto buf = makeSine(sr, testLen, 260.0, 0.35f, 2);
        const float dryRms = calcRms(buf, settle);
        processInBlocks(*proc, buf, blockSize);
        const float wetRms = calcRms(buf, settle);
        const float db = 20.0f * std::log10(wetRms / dryRms);
        check(db < -2.0f && allFinite(buf), "CLEANER reduces 260 Hz mud", std::to_string(db) + " dB");
    }

    // 11. DEEPER: boosts 70 Hz low-end weight
    {
        auto proc = makeReadyProc();
        setParam(*proc, "deeper", 0.85f);
        auto buf = makeSine(sr, testLen, 70.0, 0.25f, 2);
        const float dryRms = calcRms(buf, settle);
        processInBlocks(*proc, buf, blockSize);
        const float wetRms = calcRms(buf, settle);
        const float db = 20.0f * std::log10(wetRms / dryRms);
        check(db > 2.5f && allFinite(buf), "DEEPER boosts 70 Hz low end", "+" + std::to_string(db) + " dB");
    }

    // 12. MORE SPACE: creates real reverb tail after signal stops
    {
        auto proc = makeReadyProc();
        setParam(*proc, "more_space", 0.8f);
        juce::AudioBuffer<float> buf(2, 48000); // 1.0 s
        buf.clear();
        // 150 ms tone burst, then 850 ms silence
        for (int i = 0; i < 7200; ++i)
        {
            const float s = 0.4f * std::sin(static_cast<float>(kTwoPi * 600.0 * i / sr));
            buf.setSample(0, i, s);
            buf.setSample(1, i, s);
        }
        processInBlocks(*proc, buf, blockSize);
        const float tailRms = calcRms(buf, 12000, 24000);
        check(tailRms > 0.005f && allFinite(buf), "MORE SPACE produces reverb tail", "tailRMS=" + std::to_string(tailRms));
    }

    // 13. MORE PRESENCE: boosts 2.1 kHz more than 10 kHz (distinct from BRIGHTER)
    {
        auto proc1 = makeReadyProc();
        setParam(*proc1, "more_presence", 0.85f);
        auto b2k = makeSine(sr, testLen, 2100.0, 0.25f, 2);
        const float dry2k = calcRms(b2k, settle);
        processInBlocks(*proc1, b2k, blockSize);
        const float db2k = 20.0f * std::log10(calcRms(b2k, settle) / dry2k);

        auto proc2 = makeReadyProc();
        setParam(*proc2, "more_presence", 0.85f);
        auto b10k = makeSine(sr, testLen, 10000.0, 0.25f, 2);
        const float dry10k = calcRms(b10k, settle);
        processInBlocks(*proc2, b10k, blockSize);
        const float db10k = 20.0f * std::log10(calcRms(b10k, settle) / dry10k);

        check(db2k > 2.5f && db2k > db10k + 2.0f,
              "MORE PRESENCE focuses 2.1 kHz (distinct from BRIGHTER)",
              "2.1k=+" + std::to_string(db2k) + "dB vs 10k=" + std::to_string(db10k) + "dB");
    }

    // 14. TIGHTER: controls dynamic level & overhang
    {
        auto proc = makeReadyProc();
        setParam(*proc, "tighter", 0.9f);
        auto buf = makeSine(sr, testLen, 220.0, 0.6f, 2);
        const float dryRms = calcRms(buf, settle);
        processInBlocks(*proc, buf, blockSize);
        const float wetRms = calcRms(buf, settle);
        const float db = 20.0f * std::log10(wetRms / dryRms);
        check(db < -1.0f && allFinite(buf), "TIGHTER controls dynamics", std::to_string(db) + " dB");
    }

    // 15. All 12 intentions combined at 100% remain stable and peak-protected
    {
        auto proc = makeReadyProc();
        for (const auto& info : makeit::getIntentionInfos())
            setParam(*proc, info.paramId, 1.0f);

        auto buf = makeSine(sr, testLen, 330.0, 0.5f, 2, 0.3);
        processInBlocks(*proc, buf, blockSize);
        const float peak = calcPeak(buf);
        check(allFinite(buf) && peak <= 0.996f, "All 12 intentions maxed simultaneously stay stable", "peak=" + std::to_string(peak));
    }

    // 16. Presets, Reset, A/B, and State Save/Restore
    {
        auto proc = makeReadyProc();
        proc->loadFactoryPreset(2); // Punchy
        check(proc->detectMatchingPreset() == 2, "Preset loading (Punchy)", "matched=2");

        // Switch to slot B, load Warm, switch back to A -> still Punchy!
        proc->selectSlot(true);
        proc->loadFactoryPreset(1); // Warm
        check(proc->detectMatchingPreset() == 1, "Slot B preset (Warm)", "matched=1");

        proc->selectSlot(false);
        check(proc->detectMatchingPreset() == 2, "A/B switch restores Slot A (Punchy)", "matched=2");

        // State save & restore into a brand new processor
        juce::MemoryBlock state;
        proc->getStateInformation(state);

        auto proc2 = makeReadyProc();
        proc2->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        check(proc2->detectMatchingPreset() == 2, "State restore preserves Slot A", "matched=2");
        proc2->selectSlot(true);
        check(proc2->detectMatchingPreset() == 1, "State restore preserves Slot B", "matched=1");

        // Reset zeroes all intentions
        proc2->resetAllIntentions();
        bool allZero = true;
        for (const auto& info : makeit::getIntentionInfos())
            if (proc2->getAPVTS().getRawParameterValue(info.paramId)->load() > 1e-5f)
                allZero = false;
        check(allZero, "Reset zeroes all 12 intentions");
    }

    // 17. Multi sample-rate & buffer-size stress check
    {
        bool ok = true;
        for (double testSr : { 44100.0, 48000.0, 96000.0 })
        {
            for (int blk : { 32, 128, 512, 1024 })
            {
                auto proc = makeReadyProc(2, testSr, blk);
                proc->loadFactoryPreset(0);
                auto buf = makeSine(testSr, 4096, 500.0, 0.35f, 2, 0.25);
                processInBlocks(*proc, buf, blk);
                if (!allFinite(buf) || calcPeak(buf) > 0.996f)
                    ok = false;
            }
        }
        check(ok, "Multi sample-rate (44.1/48/96k) & buffer sizes (32..1024)");
    }

    std::cout << "\nSummary: " << (gFailures == 0 ? "ALL TESTS PASSED" : (std::to_string(gFailures) + " FAILED")) << "\n";
    return gFailures == 0 ? 0 : 1;
}
