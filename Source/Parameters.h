#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

namespace makeit
{

enum class Intention : int
{
    Brighter = 0,
    Wider,
    Warmer,
    Punchier,
    Fuller,
    Smoother,
    Louder,
    Cleaner,
    Deeper,
    MoreSpace,
    MorePresence,
    Tighter,
    Count
};

constexpr int kNumIntentions = static_cast<int>(Intention::Count);

struct IntentionInfo
{
    Intention id;
    const char* paramId;
    const char* name;
    const char* description;
};

inline const std::array<IntentionInfo, kNumIntentions>& getIntentionInfos()
{
    static const std::array<IntentionInfo, kNumIntentions> infos = {{
        { Intention::Brighter,     "brighter",      "BRIGHTER",      "Bring out more clarity and detail." },
        { Intention::Wider,        "wider",         "WIDER",         "Open up the stereo image while keeping center solid." },
        { Intention::Warmer,       "warmer",        "WARMER",        "Add gentle harmonic richness and analog warmth." },
        { Intention::Punchier,     "punchier",      "PUNCHIER",      "Enhance impact, attack, and dynamic energy." },
        { Intention::Fuller,       "fuller",        "FULLER",        "Add controlled body and weight without mud." },
        { Intention::Smoother,     "smoother",      "SMOOTHER",      "Tame harshness and roughness while keeping clarity." },
        { Intention::Louder,       "louder",        "LOUDER",        "Increase perceived loudness with clean peak control." },
        { Intention::Cleaner,      "cleaner",       "CLEANER",       "Reduce muddiness and unwanted low-mid buildup." },
        { Intention::Deeper,       "deeper",        "DEEPER",        "Enhance controlled low-end depth and foundation." },
        { Intention::MoreSpace,    "more_space",    "MORE SPACE",    "Add natural depth, room ambience, and atmosphere." },
        { Intention::MorePresence, "more_presence", "MORE PRESENCE", "Bring the sound forward so it stands out clearly." },
        { Intention::Tighter,      "tighter",       "TIGHTER",       "Keep transients and low-end focused and controlled." }
    }};
    return infos;
}

inline constexpr const char* kBypassParamId = "bypass";

struct Preset
{
    const char* name;
    std::array<float, kNumIntentions> values; // Order matches Intention enum (0.0 .. 1.0)
};

inline const std::array<Preset, 7>& getFactoryPresets()
{
    // Order: Brighter, Wider, Warmer, Punchier, Fuller, Smoother, Louder, Cleaner, Deeper, MoreSpace, MorePresence, Tighter
    static const std::array<Preset, 7> presets = {{
        { "Clean & Clear", { 0.35f, 0.20f, 0.00f, 0.15f, 0.00f, 0.20f, 0.15f, 0.45f, 0.00f, 0.00f, 0.30f, 0.25f } },
        { "Warm",          { 0.00f, 0.15f, 0.55f, 0.10f, 0.35f, 0.30f, 0.15f, 0.15f, 0.25f, 0.12f, 0.10f, 0.00f } },
        { "Punchy",        { 0.20f, 0.15f, 0.20f, 0.65f, 0.15f, 0.00f, 0.35f, 0.25f, 0.20f, 0.00f, 0.25f, 0.45f } },
        { "Wide",          { 0.25f, 0.65f, 0.15f, 0.00f, 0.15f, 0.15f, 0.10f, 0.20f, 0.00f, 0.30f, 0.15f, 0.00f } },
        { "Smooth",        { 0.10f, 0.20f, 0.35f, 0.00f, 0.20f, 0.65f, 0.10f, 0.20f, 0.10f, 0.18f, 0.15f, 0.15f } },
        { "Full",          { 0.15f, 0.25f, 0.35f, 0.20f, 0.60f, 0.15f, 0.25f, 0.20f, 0.45f, 0.12f, 0.20f, 0.15f } },
        { "Natural",       { 0.15f, 0.12f, 0.18f, 0.15f, 0.12f, 0.15f, 0.10f, 0.18f, 0.10f, 0.08f, 0.18f, 0.12f } }
    }};
    return presets;
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.reserve(kNumIntentions + 1);

    for (const auto& info : getIntentionInfos())
    {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ info.paramId, 1 },
            info.name,
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f),
            0.0f,
            juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction([](float v, int) {
                    return juce::String(juce::roundToInt(v * 100.0f)) + "%";
                })
                .withValueFromStringFunction([](const juce::String& text) {
                    return juce::jlimit(0.0f, 1.0f, text.getFloatValue() / 100.0f);
                })
        ));
    }

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ kBypassParamId, 1 },
        "Bypass",
        false
    ));

    return { params.begin(), params.end() };
}

} // namespace makeit
