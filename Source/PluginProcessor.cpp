#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

MakeitAudioProcessor::MakeitAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "MAKEIT_STATE", makeit::createParameterLayout())
{
    const auto& infos = makeit::getIntentionInfos();
    for (int i = 0; i < makeit::kNumIntentions; ++i)
        rawIntentionParams[i] = apvts.getRawParameterValue(infos[i].paramId);

    rawBypassParam = apvts.getRawParameterValue(makeit::kBypassParamId);

    slotA.fill(0.0f);
    slotB.fill(0.0f);
}

void MakeitAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    const int numCh = std::max(1, getTotalNumOutputChannels());
    engine.prepare(sampleRate, samplesPerBlock, numCh);

    std::array<float, makeit::kNumIntentions> initVals {};
    for (int i = 0; i < makeit::kNumIntentions; ++i)
        initVals[i] = rawIntentionParams[i]->load(std::memory_order_relaxed);

    const bool bp = rawBypassParam->load(std::memory_order_relaxed) >= 0.5f;
    engine.setTargetValues(initVals, bp);
}

void MakeitAudioProcessor::releaseResources()
{
    engine.reset();
}

bool MakeitAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto mainOut = layouts.getMainOutputChannelSet();
    const auto mainIn = layouts.getMainInputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    if (mainIn != mainOut)
        return false;

    return true;
}

void MakeitAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    midiMessages.clear();

    const int totalIn = getTotalNumInputChannels();
    const int totalOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (int ch = totalIn; ch < totalOut; ++ch)
        buffer.clear(ch, 0, numSamples);

    if (numSamples <= 0 || totalIn <= 0)
        return;

    // Measure input peaks
    const float inL = buffer.getMagnitude(0, 0, numSamples);
    const float inR = (totalIn > 1) ? buffer.getMagnitude(1, 0, numSamples) : inL;
    inputPeakL.store(inL, std::memory_order_relaxed);
    inputPeakR.store(inR, std::memory_order_relaxed);

    // Push latest parameter targets to DSP engine
    std::array<float, makeit::kNumIntentions> targets {};
    for (int i = 0; i < makeit::kNumIntentions; ++i)
        targets[i] = rawIntentionParams[i]->load(std::memory_order_relaxed);

    const bool bypass = rawBypassParam->load(std::memory_order_relaxed) >= 0.5f;
    engine.setTargetValues(targets, bypass);

    // Run real-time DSP
    engine.process(buffer);

    // Measure output peaks
    const float outL = buffer.getMagnitude(0, 0, numSamples);
    const float outR = (totalOut > 1) ? buffer.getMagnitude(1, 0, numSamples) : outL;
    outputPeakL.store(outL, std::memory_order_relaxed);
    outputPeakR.store(outR, std::memory_order_relaxed);

    // Push decimated mono sum into lock-free scope ring buffer for live OLED waveform
    const float* ch0 = buffer.getReadPointer(0);
    const float* ch1 = (totalOut > 1) ? buffer.getReadPointer(1) : ch0;
    int wIdx = scopeWriteIndex.load(std::memory_order_relaxed);
    for (int i = 0; i < numSamples; ++i)
    {
        if (++scopeDecimateCounter >= 8)
        {
            scopeDecimateCounter = 0;
            const float mono = 0.5f * (ch0[i] + ch1[i]);
            scopeRing[static_cast<size_t>(wIdx)].store(mono, std::memory_order_relaxed);
            wIdx = (wIdx + 1) % kScopeSize;
        }
    }
    scopeWriteIndex.store(wIdx, std::memory_order_relaxed);
}

void MakeitAudioProcessor::copyScopeSamples(std::array<float, kScopeSize>& dest) const noexcept
{
    const int start = scopeWriteIndex.load(std::memory_order_relaxed);
    for (int i = 0; i < kScopeSize; ++i)
    {
        const int idx = (start + i) % kScopeSize;
        dest[static_cast<size_t>(i)] = scopeRing[static_cast<size_t>(idx)].load(std::memory_order_relaxed);
    }
}

juce::AudioProcessorEditor* MakeitAudioProcessor::createEditor()
{
    return new MakeitAudioProcessorEditor(*this);
}

juce::AudioProcessorParameter* MakeitAudioProcessor::getBypassParameter() const
{
    return apvts.getParameter(makeit::kBypassParamId);
}

int MakeitAudioProcessor::getNumPrograms()
{
    return static_cast<int>(makeit::getFactoryPresets().size());
}

int MakeitAudioProcessor::getCurrentProgram()
{
    return (currentPresetIdx >= 0) ? currentPresetIdx : 0;
}

void MakeitAudioProcessor::setCurrentProgram(int index)
{
    loadFactoryPreset(index);
}

const juce::String MakeitAudioProcessor::getProgramName(int index)
{
    const auto& presets = makeit::getFactoryPresets();
    if (index >= 0 && index < static_cast<int>(presets.size()))
        return presets[static_cast<size_t>(index)].name;
    return {};
}

std::array<float, makeit::kNumIntentions> MakeitAudioProcessor::readCurrentValues() const
{
    std::array<float, makeit::kNumIntentions> vals {};
    for (int i = 0; i < makeit::kNumIntentions; ++i)
        vals[i] = rawIntentionParams[i]->load(std::memory_order_relaxed);
    return vals;
}

void MakeitAudioProcessor::applyValuesToParameters(const std::array<float, makeit::kNumIntentions>& values)
{
    const auto& infos = makeit::getIntentionInfos();
    for (int i = 0; i < makeit::kNumIntentions; ++i)
    {
        if (auto* param = apvts.getParameter(infos[i].paramId))
        {
            const float norm = param->convertTo0to1(values[i]);
            param->beginChangeGesture();
            param->setValueNotifyingHost(norm);
            param->endChangeGesture();
        }
    }
}

void MakeitAudioProcessor::loadFactoryPreset(int presetIndex)
{
    const auto& presets = makeit::getFactoryPresets();
    if (presetIndex < 0 || presetIndex >= static_cast<int>(presets.size()))
        return;

    currentPresetIdx = presetIndex;
    applyValuesToParameters(presets[static_cast<size_t>(presetIndex)].values);
}

void MakeitAudioProcessor::resetAllIntentions()
{
    std::array<float, makeit::kNumIntentions> zeros {};
    zeros.fill(0.0f);
    currentPresetIdx = -1;
    applyValuesToParameters(zeros);
}

void MakeitAudioProcessor::selectSlot(bool useB)
{
    if (useB == activeSlotB)
        return;

    // Save current parameters to the leaving slot
    if (activeSlotB)
        slotB = readCurrentValues();
    else
        slotA = readCurrentValues();

    activeSlotB = useB;

    // Load target slot
    applyValuesToParameters(activeSlotB ? slotB : slotA);
}

void MakeitAudioProcessor::copyActiveSlotToOther()
{
    const auto current = readCurrentValues();
    if (activeSlotB)
    {
        slotB = current;
        slotA = current;
    }
    else
    {
        slotA = current;
        slotB = current;
    }
}

int MakeitAudioProcessor::detectMatchingPreset() const
{
    const auto current = readCurrentValues();
    const auto& presets = makeit::getFactoryPresets();

    for (int p = 0; p < static_cast<int>(presets.size()); ++p)
    {
        bool match = true;
        for (int i = 0; i < makeit::kNumIntentions; ++i)
        {
            if (std::abs(current[i] - presets[static_cast<size_t>(p)].values[i]) > 0.005f)
            {
                match = false;
                break;
            }
        }
        if (match)
            return p;
    }
    return -1;
}

void MakeitAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    // Sync active slot before serializing
    if (activeSlotB)
        slotB = readCurrentValues();
    else
        slotA = readCurrentValues();

    auto state = apvts.copyState();
    state.setProperty("activeSlotB", activeSlotB, nullptr);
    state.setProperty("darkMode", darkMode.load(std::memory_order_relaxed), nullptr);

    const auto& infos = makeit::getIntentionInfos();
    for (int i = 0; i < makeit::kNumIntentions; ++i)
    {
        state.setProperty(juce::String("slotA_") + infos[i].paramId, slotA[i], nullptr);
        state.setProperty(juce::String("slotB_") + infos[i].paramId, slotB[i], nullptr);
    }

    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void MakeitAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
    {
        if (xml->hasTagName(apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml(*xml);
            activeSlotB = static_cast<bool>(tree.getProperty("activeSlotB", false));
            darkMode.store(static_cast<bool>(tree.getProperty("darkMode", true)), std::memory_order_relaxed);

            const auto& infos = makeit::getIntentionInfos();
            for (int i = 0; i < makeit::kNumIntentions; ++i)
            {
                slotA[i] = static_cast<float>(tree.getProperty(juce::String("slotA_") + infos[i].paramId, 0.0f));
                slotB[i] = static_cast<float>(tree.getProperty(juce::String("slotB_") + infos[i].paramId, 0.0f));
            }

            apvts.replaceState(tree);
            currentPresetIdx = detectMatchingPreset();
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MakeitAudioProcessor();
}
