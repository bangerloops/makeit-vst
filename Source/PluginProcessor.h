#pragma once

#include "Parameters.h"
#include "Dsp/MakeitEngine.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>

class MakeitAudioProcessor : public juce::AudioProcessor
{
public:
    MakeitAudioProcessor();
    ~MakeitAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MAKEIT"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.5; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override;

    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts; }

    // High-level controls
    void loadFactoryPreset(int presetIndex);
    void resetAllIntentions();

    // A/B state management
    bool isSlotB() const noexcept { return activeSlotB; }
    void selectSlot(bool useB);
    void copyActiveSlotToOther();

    // Lock-free metering (linear 0..1+ peak)
    float getInputLevel(int ch) const noexcept
    {
        return (ch == 0) ? inputPeakL.load(std::memory_order_relaxed)
                         : inputPeakR.load(std::memory_order_relaxed);
    }

    float getOutputLevel(int ch) const noexcept
    {
        return (ch == 0) ? outputPeakL.load(std::memory_order_relaxed)
                         : outputPeakR.load(std::memory_order_relaxed);
    }

    // Lock-free waveform scope snapshot for UI display
    static constexpr int kScopeSize = 256;
    void copyScopeSamples(std::array<float, kScopeSize>& dest) const noexcept;

    // UI theme persistence (Dark Mode default = true)
    bool isDarkMode() const noexcept { return darkMode.load(std::memory_order_relaxed); }
    void setDarkMode(bool useDark) noexcept { darkMode.store(useDark, std::memory_order_relaxed); }

    // Detects if current parameters match one of the factory presets (-1 if Custom)
    int detectMatchingPreset() const;

private:
    juce::AudioProcessorValueTreeState apvts;
    makeit::MakeitEngine engine;

    std::array<std::atomic<float>*, makeit::kNumIntentions> rawIntentionParams {};
    std::atomic<float>* rawBypassParam = nullptr;

    // A/B slots
    std::array<float, makeit::kNumIntentions> slotA {};
    std::array<float, makeit::kNumIntentions> slotB {};
    bool activeSlotB = false;
    int currentPresetIdx = -1;

    // Atomic meters updated on audio thread
    std::atomic<float> inputPeakL { 0.0f };
    std::atomic<float> inputPeakR { 0.0f };
    std::atomic<float> outputPeakL { 0.0f };
    std::atomic<float> outputPeakR { 0.0f };

    // Lock-free circular buffer for live UI waveform scope
    std::array<std::atomic<float>, kScopeSize> scopeRing {};
    std::atomic<int> scopeWriteIndex { 0 };
    int scopeDecimateCounter = 0;

    // Persisted UI theme
    std::atomic<bool> darkMode { true };

    std::array<float, makeit::kNumIntentions> readCurrentValues() const;
    void applyValuesToParameters(const std::array<float, makeit::kNumIntentions>& values);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MakeitAudioProcessor)
};
