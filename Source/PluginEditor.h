#pragma once

#include "PluginProcessor.h"
#include "MakeitAssets.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <memory>

struct ThemePalette
{
    bool isDark = true;
    juce::Colour bg;
    juce::Colour panel;
    juce::Colour well;
    juce::Colour displayBg;
    juce::Colour divider;
    juce::Colour highlight;
    juce::Colour shadow;
    juce::Colour controlTop;
    juce::Colour controlBot;
    juce::Colour knobTop;
    juce::Colour knobBot;
    juce::Colour text;
    juce::Colour label;
    juce::Colour muted;
    juce::Colour accent;
    juce::Colour accentBright;
    juce::Colour statusGreen;
    juce::Colour clipRed;

    static ThemePalette dark();
    static ThemePalette light();
};

class HairlineSignalDisplay : public juce::Component
{
public:
    HairlineSignalDisplay();

    void setTheme(const ThemePalette& p) { palette = p; repaint(); }
    void updateTelemetry(const std::array<float, MakeitAudioProcessor::kScopeSize>& scope,
                         float activeAmount,
                         float inL, float inR,
                         float outL, float outR,
                         bool bypassed);

    void paint(juce::Graphics& g) override;

private:
    static constexpr int kNumBars = 96;
    ThemePalette palette = ThemePalette::dark();
    std::array<float, kNumBars> barHeights {};
    float shapeMix = 0.0f;
    float inDb = -60.0f;
    float outDb = -60.0f;
    float outNormL = 0.0f;
    float outNormR = 0.0f;
    bool isBypassed = false;
};

class PowerLedButton : public juce::ToggleButton
{
public:
    PowerLedButton();
    void setTheme(const ThemePalette& p) { palette = p; repaint(); }
    void paintButton(juce::Graphics& g, bool highlighted, bool down) override;

private:
    ThemePalette palette = ThemePalette::dark();
};

class ThemeSwitchButton : public juce::Button
{
public:
    ThemeSwitchButton();
    void setTheme(const ThemePalette& p) { palette = p; repaint(); }
    void paintButton(juce::Graphics& g, bool highlighted, bool down) override;

private:
    ThemePalette palette = ThemePalette::dark();
};

class MakeitLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MakeitLookAndFeel();
    void applyTheme(const ThemePalette& p);

    void drawLinearSlider(juce::Graphics& g,
                          int x, int y, int width, int height,
                          float sliderPos, float minSliderPos, float maxSliderPos,
                          const juce::Slider::SliderStyle style,
                          juce::Slider& slider) override;

    void drawButtonBackground(juce::Graphics& g,
                              juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override;

    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox& box) override;

private:
    ThemePalette palette = ThemePalette::dark();
};

class IntentionStrip : public juce::Component
{
public:
    IntentionStrip(const makeit::IntentionInfo& info,
                   juce::AudioProcessorValueTreeState& apvts);

    void setTheme(const ThemePalette& p);
    void setBypassedVisual(bool bypassed);
    float getCurrentValue() const noexcept { return static_cast<float>(slider.getValue()); }

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    makeit::IntentionInfo info;
    ThemePalette palette = ThemePalette::dark();

    juce::Label nameLabel;
    juce::Label valueLabel;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    bool isBypassed = false;

    void updateValueLabel();
};

class MakeitAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::Timer
{
public:
    explicit MakeitAudioProcessorEditor(MakeitAudioProcessor& processor);
    ~MakeitAudioProcessorEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void forceTelemetryRefresh() { timerCallback(); }

private:
    void timerCallback() override;
    void refreshHeaderState();
    void applyTheme(bool dark);
    void stepPreset(int delta);
    void drawMakeitWordmark(juce::Graphics& g, juce::Rectangle<float> bounds) const;

    MakeitAudioProcessor& processorRef;
    ThemePalette palette = ThemePalette::dark();
    MakeitLookAndFeel lookAndFeel;

    // Only official Nouita brand asset
    juce::Image nouitaWordmark;

    // Header controls
    juce::TextButton prevPresetButton { "<" };
    juce::ComboBox presetBox;
    juce::TextButton nextPresetButton { ">" };
    juce::TextButton slotAButton { "A" };
    juce::TextButton slotBButton { "B" };
    juce::TextButton copySlotButton { "COPY" };
    juce::TextButton resetButton { "RESET" };
    ThemeSwitchButton themeButton;
    PowerLedButton bypassButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;

    // Hairline live feedback display
    HairlineSignalDisplay signalDisplay;

    // 12 Intention strips ordered by signal flow in 4 groups x 3 rows
    std::array<std::unique_ptr<IntentionStrip>, makeit::kNumIntentions> strips;

    // Layout rects
    juce::Rectangle<int> brandRect;
    juce::Rectangle<int> presetWellRect;
    juce::Rectangle<int> controlWellRect;
    juce::Rectangle<int> nouitaRect;
    std::array<juce::Rectangle<int>, 4> groupRects;

    bool updatingPresetBox = false;
    std::array<float, MakeitAudioProcessor::kScopeSize> scopeScratch {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MakeitAudioProcessorEditor)
};
