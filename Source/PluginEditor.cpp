#include "PluginEditor.h"
#include <cmath>

namespace
{
float linearToNormMeter(float linear)
{
    if (linear <= 1e-5f)
        return 0.0f;
    const float db = 20.0f * std::log10(linear);
    return juce::jlimit(0.0f, 1.0f, (db + 54.0f) / 54.0f);
}

// Deterministic ultra-fine anodized aluminum bead-blast noise tile (generated once)
const juce::Image& getAnodizedGrainTile()
{
    static juce::Image tile;
    if (!tile.isValid())
    {
        tile = juce::Image(juce::Image::ARGB, 96, 96, true);
        uint32_t s = 0x9e3779b9u;
        for (int y = 0; y < 96; ++y)
        {
            for (int x = 0; x < 96; ++x)
            {
                s = s * 1664525u + 1013904223u;
                const uint8_t v = static_cast<uint8_t>((s >> 24) & 0xff);
                const uint8_t a = static_cast<uint8_t>(v > 128 ? 9 : 6);
                const uint8_t lum = (v > 128) ? 255 : 0;
                tile.setPixelAt(x, y, juce::Colour::fromRGBA(lum, lum, lum, a));
            }
        }
    }
    return tile;
}

// Signal-flow grouping: 4 columns x 3 rows
constexpr std::array<const char*, 4> kGroupTitles = {
    "TONE", "BODY", "DYNAMICS", "SPACE"
};

constexpr std::array<makeit::Intention, makeit::kNumIntentions> kSignalFlowOrder = {
    // Column 0: TONE
    makeit::Intention::Cleaner,
    makeit::Intention::Brighter,
    makeit::Intention::MorePresence,
    // Column 1: BODY
    makeit::Intention::Deeper,
    makeit::Intention::Fuller,
    makeit::Intention::Warmer,
    // Column 2: DYNAMICS
    makeit::Intention::Punchier,
    makeit::Intention::Tighter,
    makeit::Intention::Louder,
    // Column 3: SPACE
    makeit::Intention::Wider,
    makeit::Intention::MoreSpace,
    makeit::Intention::Smoother
};
} // namespace

//==============================================================================
// ThemePalette — Photorealistic Bead-Blasted Anodized Hardware (Dark & Light)
//==============================================================================
ThemePalette ThemePalette::dark()
{
    ThemePalette p;
    p.isDark       = true;
    p.bg           = juce::Colour(0xff09090d);
    p.panel        = juce::Colour(0xff191b21); // Satin anodized graphite-black
    p.well         = juce::Colour(0xff111217); // Recessed machined bay
    p.displayBg    = juce::Colour(0xff060709); // Deep jet-black OLED glass
    p.divider      = juce::Colour(0xff2a2d36);
    p.highlight    = juce::Colour(0x2cffffff); // Crisp metallic top-left catch light
    p.shadow       = juce::Colour(0xdc000000);
    p.controlTop   = juce::Colour(0xff2c2f39); // Raised anodized keycap top
    p.controlBot   = juce::Colour(0xff17191f); // Raised anodized keycap bottom
    p.knobTop      = juce::Colour(0xff464a58); // Satin gunmetal thumb top
    p.knobBot      = juce::Colour(0xff191b22); // Satin gunmetal thumb base
    p.text         = juce::Colour(0xfff4f5f8);
    p.label        = juce::Colour(0xffb4b8c4);
    p.muted        = juce::Colour(0xff676c7a);
    p.accent       = juce::Colour(0xfff52235); // Exact crimson LED #f52235
    p.accentBright = juce::Colour(0xffff6675); // Hot LED core highlight
    p.statusGreen  = juce::Colour(0xff3ce891);
    p.clipRed      = juce::Colour(0xffff3347);
    return p;
}

ThemePalette ThemePalette::light()
{
    ThemePalette p;
    p.isDark       = false;
    p.bg           = juce::Colour(0xffcfd4de);
    p.panel        = juce::Colour(0xffeaedf3); // Bead-blasted anodized silver
    p.well         = juce::Colour(0xffdde1ea); // Recessed machined silver bay
    p.displayBg    = juce::Colour(0xff08090c); // Jet-black OLED glass contrast
    p.divider      = juce::Colour(0xffc3c9d6);
    p.highlight    = juce::Colour(0xe8ffffff);
    p.shadow       = juce::Colour(0x45000000);
    p.controlTop   = juce::Colour(0xfffbfcfe);
    p.controlBot   = juce::Colour(0xffdce1eb);
    p.knobTop      = juce::Colour(0xffffffff);
    p.knobBot      = juce::Colour(0xffcfd5e2);
    p.text         = juce::Colour(0xff16181f);
    p.label        = juce::Colour(0xff525866);
    p.muted        = juce::Colour(0xff8990a0);
    p.accent       = juce::Colour(0xffe61b2e);
    p.accentBright = juce::Colour(0xffff5e6d);
    p.statusGreen  = juce::Colour(0xff1db96a);
    p.clipRed      = juce::Colour(0xffe61b2e);
    return p;
}

//==============================================================================
// MakeitLookAndFeel — Physical Milled Faders & Raised Hardware Keycaps
//==============================================================================
MakeitLookAndFeel::MakeitLookAndFeel()
{
    applyTheme(ThemePalette::dark());
}

void MakeitLookAndFeel::applyTheme(const ThemePalette& p)
{
    palette = p;
    setColour(juce::ResizableWindow::backgroundColourId, p.bg);
    setColour(juce::ComboBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    setColour(juce::ComboBox::textColourId, p.text);
    setColour(juce::ComboBox::arrowColourId, juce::Colours::transparentBlack);

    setColour(juce::PopupMenu::backgroundColourId, p.isDark ? juce::Colour(0xff181a20) : juce::Colour(0xfff6f8fb));
    setColour(juce::PopupMenu::textColourId, p.text);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, p.accent.withAlpha(0.22f));
    setColour(juce::PopupMenu::highlightedTextColourId, p.text);

    setColour(juce::TextButton::buttonColourId, p.controlTop);
    setColour(juce::TextButton::buttonOnColourId, p.accent);
    setColour(juce::TextButton::textColourOffId, p.label);
    setColour(juce::TextButton::textColourOnId, juce::Colours::white);
}

void MakeitLookAndFeel::drawLinearSlider(juce::Graphics& g,
                                         int x, int y, int width, int height,
                                         float sliderPos, float /*minSliderPos*/, float /*maxSliderPos*/,
                                         const juce::Slider::SliderStyle /*style*/,
                                         juce::Slider& slider)
{
    const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
    const float startX = static_cast<float>(x) + 9.0f;
    const float endX = static_cast<float>(x + width) - 9.0f;
    const float trackW = std::max(1.0f, endX - startX);
    const float clampedPos = juce::jlimit(startX, endX, sliderPos);
    const float trackH = 9.0f;

    const bool enabled = slider.isEnabled();
    const float val = static_cast<float>(slider.getValue());
    const bool active = (val > 0.002f && enabled);

    const auto slot = juce::Rectangle<float>(startX, cy - trackH * 0.5f, trackW, trackH);

    // 1. Deep milled hardware fader groove
    g.setColour(palette.isDark ? juce::Colour(0xff060709) : juce::Colour(0xffc6ccd8));
    g.fillRoundedRectangle(slot, trackH * 0.5f);

    // Top inner cavity shadow
    g.setColour(juce::Colours::black.withAlpha(palette.isDark ? 0.90f : 0.28f));
    g.drawLine(startX + 4.0f, slot.getY() + 0.8f, endX - 4.0f, slot.getY() + 0.8f, 1.3f);

    // Crisp metallic lower rim catch-light
    g.setColour(palette.highlight.withAlpha(palette.isDark ? 0.14f : 0.90f));
    g.drawLine(startX + 4.0f, slot.getBottom() + 0.7f, endX - 4.0f, slot.getBottom() + 0.7f, 1.0f);

    // 2. Luminous crimson LED light-pipe bar + subtle faceplate spill glow
    if (val > 0.002f)
    {
        const float fillW = std::max(5.0f, clampedPos - startX - 1.5f);
        const auto fillRect = juce::Rectangle<float>(startX + 1.5f, cy - 2.8f, fillW, 5.6f);

        if (active)
        {
            // Soft outer red bloom onto anodized metal
            g.setColour(palette.accent.withAlpha(palette.isDark ? 0.22f : 0.14f));
            g.fillRoundedRectangle(fillRect.expanded(3.0f, 3.5f), 5.5f);

            // Inner intense glow
            g.setColour(palette.accent.withAlpha(palette.isDark ? 0.42f : 0.25f));
            g.fillRoundedRectangle(fillRect.expanded(1.0f, 1.2f), 3.8f);
        }

        juce::ColourGradient barGrad(
            active ? palette.accent.darker(0.10f) : palette.muted, startX, cy - 2.8f,
            active ? palette.accentBright : palette.muted, clampedPos, cy + 2.8f, false);
        g.setGradientFill(barGrad);
        g.fillRoundedRectangle(fillRect, 2.8f);

        // Specular hot core line along center of LED bar
        if (active)
        {
            g.setColour(juce::Colours::white.withAlpha(0.28f));
            g.drawLine(fillRect.getX() + 3.0f, cy - 0.6f, fillRect.getRight() - 2.0f, cy - 0.6f, 0.9f);
        }
    }

    // 3. Photorealistic 3D Satin Gunmetal / Ceramic Thumb Cap
    const float r = 7.4f;

    // Realistic soft directional cast shadow (offset down-right)
    g.setColour(juce::Colours::black.withAlpha(palette.isDark ? 0.78f : 0.30f));
    g.fillEllipse(clampedPos - r + 1.2f, cy - r + 2.6f, r * 2.0f, r * 2.0f);

    // Soft crimson under-glow behind thumb when active
    if (active)
    {
        g.setColour(palette.accent.withAlpha(palette.isDark ? 0.32f : 0.18f));
        g.fillEllipse(clampedPos - r - 2.5f, cy - r - 2.5f, (r + 2.5f) * 2.0f, (r + 2.5f) * 2.0f);
    }

    // 3D top-left lit spherical/machined metallic body
    juce::ColourGradient cap(
        palette.knobTop, clampedPos - r * 0.35f, cy - r * 0.45f,
        palette.knobBot, clampedPos + r * 0.55f, cy + r * 0.65f, true);
    g.setGradientFill(cap);
    g.fillEllipse(clampedPos - r, cy - r, r * 2.0f, r * 2.0f);

    // Outer luminous crimson LED ring (when active) or machined bevel rim (when 0%)
    g.setColour(active ? palette.accent : (palette.isDark ? juce::Colour(0xff3c404d) : palette.divider));
    g.drawEllipse(clampedPos - r + 0.6f, cy - r + 0.6f, (r - 0.6f) * 2.0f, (r - 0.6f) * 2.0f, active ? 1.85f : 1.0f);

    // Subtle specular metallic sheen at top-left of thumb cap
    g.setColour(juce::Colours::white.withAlpha(palette.isDark ? 0.32f : 0.85f));
    g.fillEllipse(clampedPos - 3.2f, cy - 4.4f, 4.4f, 2.2f);
}

void MakeitLookAndFeel::drawButtonBackground(juce::Graphics& g,
                                             juce::Button& button,
                                             const juce::Colour& /*backgroundColour*/,
                                             bool highlighted,
                                             bool down)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    const bool isOn = button.getToggleState();

    // Soft cast shadow under raised hardware keycap
    if (!down)
    {
        g.setColour(palette.shadow.withAlpha(palette.isDark ? 0.72f : 0.25f));
        g.fillRoundedRectangle(bounds.translated(0.0f, 1.8f), 5.5f);
    }

    // Glowing red under-spill when button is backlit ON (like the 'A' keycap in the render!)
    if (isOn)
    {
        g.setColour(palette.accent.withAlpha(palette.isDark ? 0.32f : 0.20f));
        g.fillRoundedRectangle(bounds.expanded(2.5f), 7.5f);
    }

    auto topC = isOn ? palette.accentBright.interpolatedWith(palette.accent, 0.55f) : palette.controlTop;
    auto botC = isOn ? palette.accent.darker(0.24f) : palette.controlBot;
    if (down)
        std::swap(topC, botC);
    else if (highlighted)
    {
        topC = topC.brighter(0.10f);
        botC = botC.brighter(0.06f);
    }

    juce::ColourGradient grad(topC, bounds.getX(), bounds.getY(),
                              botC, bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(bounds, 5.5f);

    // Crisp 1px top specular bevel highlight
    g.setColour(isOn ? juce::Colours::white.withAlpha(0.38f) : palette.highlight.withAlpha(palette.isDark ? 0.22f : 0.90f));
    g.drawLine(bounds.getX() + 4.0f, bounds.getY() + 1.0f, bounds.getRight() - 4.0f, bounds.getY() + 1.0f, 1.0f);

    g.setColour(isOn ? palette.accent.darker(0.30f) : (palette.isDark ? juce::Colour(0xff0b0c10) : palette.divider));
    g.drawRoundedRectangle(bounds, 5.5f, 1.0f);
}

void MakeitLookAndFeel::drawComboBox(juce::Graphics& /*g*/, int /*width*/, int /*height*/, bool /*isButtonDown*/,
                                     int /*buttonX*/, int /*buttonY*/, int /*buttonW*/, int /*buttonH*/,
                                     juce::ComboBox& /*box*/)
{
}

//==============================================================================
// PowerLedButton — Recessed Socket + Backlit Crimson Ring Power Button
//==============================================================================
PowerLedButton::PowerLedButton()
    : juce::ToggleButton("Bypass")
{
    setTooltip("Power / Global Bypass");
}

void PowerLedButton::paintButton(juce::Graphics& g, bool highlighted, bool down)
{
    const auto bounds = getLocalBounds().toFloat().reduced(1.0f);
    const float side = std::min(bounds.getWidth(), bounds.getHeight());
    const auto circle = juce::Rectangle<float>(bounds.getCentreX() - side * 0.5f,
                                               bounds.getCentreY() - side * 0.5f,
                                               side, side);
    const bool bypassed = getToggleState();

    // Soft cast shadow / red halo
    if (!bypassed)
    {
        g.setColour(palette.accent.withAlpha(highlighted ? 0.34f : 0.22f));
        g.fillEllipse(circle.expanded(2.5f));
    }
    else
    {
        g.setColour(palette.shadow.withAlpha(0.55f));
        g.fillEllipse(circle.translated(0.0f, 1.5f));
    }

    auto topC = down ? palette.controlBot : (highlighted ? palette.controlTop.brighter(0.10f) : palette.controlTop);
    auto botC = down ? palette.controlTop : palette.controlBot;
    juce::ColourGradient cap(topC, circle.getX(), circle.getY(), botC, circle.getX(), circle.getBottom(), false);
    g.setGradientFill(cap);
    g.fillEllipse(circle);

    g.setColour(bypassed ? palette.divider : palette.accent.withAlpha(0.85f));
    g.drawEllipse(circle, 1.35f);

    const float r = side * 0.25f;
    const float cx = circle.getCentreX();
    const float cy = circle.getCentreY() + 0.5f;
    juce::Path p;
    p.addCentredArc(cx, cy, r, r, 0.0f, 0.55f, juce::MathConstants<float>::twoPi - 0.55f, true);

    if (!bypassed)
    {
        g.setColour(palette.accent.withAlpha(0.35f));
        g.strokePath(p, juce::PathStrokeType(4.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour(bypassed ? palette.muted : palette.accentBright);
    g.strokePath(p, juce::PathStrokeType(1.75f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.drawLine(cx, cy - r - 1.6f, cx, cy - 0.5f, 1.75f);
}

//==============================================================================
// ThemeSwitchButton — Raised Hardware Keycap Sun / Moon Toggle
//==============================================================================
ThemeSwitchButton::ThemeSwitchButton()
    : juce::Button("Theme")
{
    setTooltip("Switch Dark / Light Mode");
}

void ThemeSwitchButton::paintButton(juce::Graphics& g, bool highlighted, bool down)
{
    const auto bounds = getLocalBounds().toFloat().reduced(0.5f);
    if (!down)
    {
        g.setColour(palette.shadow.withAlpha(palette.isDark ? 0.68f : 0.24f));
        g.fillRoundedRectangle(bounds.translated(0.0f, 1.6f), 5.5f);
    }

    auto topC = down ? palette.controlBot : (highlighted ? palette.controlTop.brighter(0.10f) : palette.controlTop);
    auto botC = down ? palette.controlTop : palette.controlBot;
    juce::ColourGradient grad(topC, bounds.getX(), bounds.getY(), botC, bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(bounds, 5.5f);

    g.setColour(palette.highlight.withAlpha(palette.isDark ? 0.22f : 0.90f));
    g.drawLine(bounds.getX() + 4.0f, bounds.getY() + 1.0f, bounds.getRight() - 4.0f, bounds.getY() + 1.0f, 1.0f);
    g.setColour(palette.isDark ? juce::Colour(0xff0b0c10) : palette.divider);
    g.drawRoundedRectangle(bounds, 5.5f, 1.0f);

    const float cx = bounds.getCentreX();
    const float cy = bounds.getCentreY();
    if (palette.isDark)
    {
        g.setColour(palette.text);
        g.fillEllipse(cx - 3.0f, cy - 3.0f, 6.0f, 6.0f);
        for (int i = 0; i < 8; ++i)
        {
            const float a = static_cast<float>(i) * juce::MathConstants<float>::pi * 0.25f;
            g.drawLine(cx + std::cos(a) * 4.5f, cy + std::sin(a) * 4.5f,
                       cx + std::cos(a) * 6.2f, cy + std::sin(a) * 6.2f, 1.15f);
        }
    }
    else
    {
        g.setColour(palette.text);
        g.fillEllipse(cx - 4.6f, cy - 4.6f, 9.2f, 9.2f);
        g.setColour(topC);
        g.fillEllipse(cx - 1.4f, cy - 5.8f, 8.2f, 8.2f);
    }
}

//==============================================================================
// HairlineSignalDisplay — Deep Glossy Black OLED Glass + Luminous Crimson Bloom
//==============================================================================
HairlineSignalDisplay::HairlineSignalDisplay()
{
    barHeights.fill(0.0f);
}

void HairlineSignalDisplay::updateTelemetry(const std::array<float, MakeitAudioProcessor::kScopeSize>& scope,
                                            float activeAmount,
                                            float inL, float inR,
                                            float outL, float outR,
                                            bool bypassed)
{
    shapeMix = juce::jlimit(0.0f, 1.0f, activeAmount);
    isBypassed = bypassed;

    const float inPk = std::max(inL, inR);
    const float outPk = std::max(outL, outR);
    const float targetInDb = (inPk > 1e-5f) ? (20.0f * std::log10(inPk)) : -60.0f;
    const float targetOutDb = (outPk > 1e-5f) ? (20.0f * std::log10(outPk)) : -60.0f;

    inDb  = (targetInDb > inDb)   ? targetInDb  : std::max(-60.0f, inDb - 1.0f);
    outDb = (targetOutDb > outDb) ? targetOutDb : std::max(-60.0f, outDb - 1.0f);

    const float nL = linearToNormMeter(outL);
    const float nR = linearToNormMeter(outR);
    outNormL = (nL > outNormL) ? nL : (outNormL * 0.86f);
    outNormR = (nR > outNormR) ? nR : (outNormR * 0.86f);

    constexpr int stride = MakeitAudioProcessor::kScopeSize / kNumBars;
    for (int i = 0; i < kNumBars; ++i)
    {
        float peak = 0.0f;
        const int base = (i * MakeitAudioProcessor::kScopeSize) / kNumBars;
        for (int k = 0; k < std::max(1, stride); ++k)
            peak = std::max(peak, std::abs(scope[static_cast<size_t>((base + k) % MakeitAudioProcessor::kScopeSize)]));

        const float target = juce::jlimit(0.0f, 1.0f, peak * 1.48f);
        barHeights[static_cast<size_t>(i)] = (target > barHeights[static_cast<size_t>(i)])
            ? (barHeights[static_cast<size_t>(i)] * 0.35f + target * 0.65f)
            : (barHeights[static_cast<size_t>(i)] * 0.84f);
    }

    repaint();
}

void HairlineSignalDisplay::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    // Recessed glossy black OLED glass
    juce::ColourGradient oledGrad(juce::Colour(0xff0b0c10), bounds.getX(), bounds.getY(),
                                  palette.displayBg, bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill(oledGrad);
    g.fillRoundedRectangle(bounds, 10.0f);

    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(bounds.reduced(0.5f), 9.5f);
        g.reduceClipRegion(clip);

        const float midY = bounds.getCentreY() - 5.0f;
        const float padX = 22.0f;

        // Ambient crimson OLED back-glow when signal is active
        if (!isBypassed && shapeMix > 0.02f)
        {
            juce::ColourGradient ambientRed(palette.accent.withAlpha(0.11f * shapeMix),
                                            bounds.getCentreX(), midY,
                                            juce::Colours::transparentBlack,
                                            bounds.getCentreX(), bounds.getBottom(), true);
            g.setGradientFill(ambientRed);
            g.fillRect(bounds);
        }

        // Subtle horizon hairline
        g.setColour(juce::Colours::white.withAlpha(0.05f));
        g.drawHorizontalLine(juce::roundToInt(midY), bounds.getX() + padX, bounds.getRight() - padX);

        // 96 Luminous Hairline Vertical Bars with multi-pass LED bloom
        const float plotW = bounds.getWidth() - padX * 2.0f;
        const float maxHalfH = (bounds.getHeight() - 40.0f) * 0.49f;
        const float pitch = plotW / static_cast<float>(kNumBars - 1);

        const juce::Colour dryCol(0xff4a505e);
        const juce::Colour activeCol = isBypassed ? dryCol : dryCol.interpolatedWith(palette.accent, 0.30f + 0.70f * shapeMix);
        const juce::Colour coreCol   = isBypassed ? dryCol.brighter(0.2f) : palette.accentBright;

        for (int i = 0; i < kNumBars; ++i)
        {
            const float bx = bounds.getX() + padX + static_cast<float>(i) * pitch;
            const float normX = static_cast<float>(i) / static_cast<float>(kNumBars - 1);
            const float win = 0.22f + 0.78f * std::sin(normX * juce::MathConstants<float>::pi);
            const float h = std::max(2.0f, barHeights[static_cast<size_t>(i)] * maxHalfH * win);

            // Soft wide crimson bloom
            if (!isBypassed && shapeMix > 0.02f && h > 6.0f)
            {
                g.setColour(palette.accent.withAlpha(0.16f * shapeMix));
                g.fillRoundedRectangle(bx - 3.2f, midY - h - 1.0f, 6.4f, (h + 1.0f) * 2.0f, 3.0f);
            }

            // Crisp bar body
            g.setColour(h > 3.5f ? activeCol : dryCol.withAlpha(0.45f));
            g.fillRoundedRectangle(bx - 0.9f, midY - h, 1.8f, h * 2.0f, 0.9f);

            // Luminous center highlight on strong peaks
            if (!isBypassed && h > 14.0f)
            {
                g.setColour(coreCol.withAlpha(0.55f * shapeMix));
                g.fillRect(bx - 0.45f, midY - h * 0.65f, 0.9f, h * 1.30f);
            }
        }

        // Corner tabular readouts (IN left, OUT + glowing hairline stereo bar right)
        const float footY = bounds.getBottom() - 22.0f;
        g.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(), 10.5f, juce::Font::bold));

        const juce::String inStr = (inDb <= -59.0f) ? "IN  -inf dB" : ("IN  " + juce::String(inDb, 1) + " dB");
        g.setColour(juce::Colour(0xff8e94a4));
        g.drawText(inStr, juce::Rectangle<float>(bounds.getX() + 16.0f, footY, 120.0f, 16.0f), juce::Justification::centredLeft);

        const float barW = 114.0f;
        const float barX = bounds.getRight() - barW - 16.0f;
        const auto drawOutTrack = [&](float ry, float norm)
        {
            g.setColour(juce::Colours::white.withAlpha(0.08f));
            g.fillRoundedRectangle(barX, ry, barW, 3.2f, 1.6f);
            if (norm > 0.005f)
            {
                g.setColour(palette.accent.withAlpha(0.28f));
                g.fillRoundedRectangle(barX - 1.0f, ry - 1.2f, barW * norm + 2.0f, 5.6f, 2.5f);
                g.setColour(norm > 0.96f ? palette.clipRed : palette.accent);
                g.fillRoundedRectangle(barX, ry, barW * norm, 3.2f, 1.6f);
            }
        };
        drawOutTrack(footY + 3.8f, outNormL);
        drawOutTrack(footY + 9.4f, outNormR);

        const juce::String outStr = (outDb <= -59.0f) ? "OUT  -inf dB" : ("OUT  " + juce::String(outDb, 1) + " dB");
        g.setColour(juce::Colour(0xffdcdfe8));
        g.drawText(outStr, juce::Rectangle<float>(barX - 108.0f, footY, 100.0f, 16.0f), juce::Justification::centredRight);

        // Realistic satin glass reflection gradient across top 38%
        juce::ColourGradient glassSheen(juce::Colours::white.withAlpha(0.055f), bounds.getX(), bounds.getY(),
                                        juce::Colours::transparentBlack, bounds.getX(), bounds.getY() + bounds.getHeight() * 0.40f, false);
        g.setGradientFill(glassSheen);
        g.fillRect(bounds.withHeight(bounds.getHeight() * 0.40f));

        // Deep top-edge inner bezel shadow
        juce::ColourGradient topShad(juce::Colours::black.withAlpha(0.78f), bounds.getX(), bounds.getY(),
                                     juce::Colours::transparentBlack, bounds.getX(), bounds.getY() + 14.0f, false);
        g.setGradientFill(topShad);
        g.fillRect(bounds.withHeight(14.0f));
    }

    // Machined recessed bezel edge + bright lower catch-light
    g.setColour(juce::Colours::black.withAlpha(palette.isDark ? 0.88f : 0.35f));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, 1.2f);
    g.setColour(palette.highlight.withAlpha(palette.isDark ? 0.16f : 0.90f));
    g.drawLine(bounds.getX() + 10.0f, bounds.getBottom() + 0.6f, bounds.getRight() - 10.0f, bounds.getBottom() + 0.6f, 1.0f);
}

//==============================================================================
// IntentionStrip — Photorealistic Recessed LED Lens + Label + Milled Slider
//==============================================================================
IntentionStrip::IntentionStrip(const makeit::IntentionInfo& intentionInfo,
                               juce::AudioProcessorValueTreeState& apvts)
    : info(intentionInfo)
{
    nameLabel.setText(info.name, juce::dontSendNotification);
    nameLabel.setFont(juce::Font(11.0f, juce::Font::bold));
    nameLabel.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(nameLabel);

    valueLabel.setText("0%", juce::dontSendNotification);
    valueLabel.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::bold));
    valueLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(valueLabel);

    slider.setSliderStyle(juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    slider.setDoubleClickReturnValue(true, 0.0);
    slider.setTooltip(info.description);
    slider.onValueChange = [this]() { updateValueLabel(); };
    addAndMakeVisible(slider);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, info.paramId, slider);

    setTheme(ThemePalette::dark());
}

void IntentionStrip::setTheme(const ThemePalette& p)
{
    palette = p;
    updateValueLabel();
    repaint();
}

void IntentionStrip::updateValueLabel()
{
    const int pct = juce::roundToInt(slider.getValue() * 100.0);
    valueLabel.setText(juce::String(pct) + "%", juce::dontSendNotification);

    const bool active = (pct > 0 && !isBypassed);
    nameLabel.setColour(juce::Label::textColourId,
                        isBypassed ? palette.muted : (active ? palette.text : palette.label));
    valueLabel.setColour(juce::Label::textColourId,
                         isBypassed ? palette.muted : (active ? palette.text : palette.muted));
    repaint();
}

void IntentionStrip::setBypassedVisual(bool bypassed)
{
    if (isBypassed == bypassed)
        return;
    isBypassed = bypassed;
    slider.setEnabled(!bypassed);
    updateValueLabel();
}

void IntentionStrip::paint(juce::Graphics& g)
{
    // Realistic recessed 3D crimson LED lens with hot core & soft bloom
    const float val = static_cast<float>(slider.getValue());
    const bool active = (val > 0.005f && !isBypassed);
    const float cx = 5.5f;
    const float cy = 10.5f;

    // Tiny recessed socket
    g.setColour(juce::Colours::black.withAlpha(palette.isDark ? 0.70f : 0.20f));
    g.fillEllipse(cx - 3.4f, cy - 3.4f, 6.8f, 6.8f);

    if (active)
    {
        // Radial red bloom onto anodized panel
        g.setColour(palette.accent.withAlpha(palette.isDark ? 0.34f : 0.22f));
        g.fillEllipse(cx - 6.0f, cy - 6.0f, 12.0f, 12.0f);

        g.setColour(palette.accent);
        g.fillEllipse(cx - 2.6f, cy - 2.6f, 5.2f, 5.2f);

        // Hot specular pinpoint in center of LED lens
        g.setColour(palette.accentBright.brighter(0.45f));
        g.fillEllipse(cx - 1.1f, cy - 1.2f, 2.2f, 2.2f);
    }
    else
    {
        g.setColour(palette.isDark ? juce::Colour(0xff2c2f3a) : juce::Colour(0xffbcc3d0));
        g.fillEllipse(cx - 2.3f, cy - 2.3f, 4.6f, 4.6f);
    }
}

void IntentionStrip::resized()
{
    auto area = getLocalBounds();
    auto topRow = area.removeFromTop(20);
    topRow.removeFromLeft(14);
    valueLabel.setBounds(topRow.removeFromRight(40));
    nameLabel.setBounds(topRow);

    area.removeFromTop(4);
    slider.setBounds(area.removeFromTop(24));
}

//==============================================================================
// MakeitAudioProcessorEditor
//==============================================================================
MakeitAudioProcessorEditor::MakeitAudioProcessorEditor(MakeitAudioProcessor& p)
    : AudioProcessorEditor(&p), processorRef(p)
{
    setLookAndFeel(&lookAndFeel);

    nouitaWordmark = juce::ImageCache::getFromMemory(MakeitAssets::nouita_wordmark_png,
                                                     MakeitAssets::nouita_wordmark_pngSize);

    prevPresetButton.onClick = [this]() { stepPreset(-1); };
    nextPresetButton.onClick = [this]() { stepPreset(1); };
    addAndMakeVisible(prevPresetButton);
    addAndMakeVisible(nextPresetButton);

    presetBox.addItem("CUSTOM", 1);
    const auto& presets = makeit::getFactoryPresets();
    for (int i = 0; i < static_cast<int>(presets.size()); ++i)
        presetBox.addItem(juce::String(presets[static_cast<size_t>(i)].name).toUpperCase(), i + 2);
    presetBox.setSelectedId(1, juce::dontSendNotification);
    presetBox.setJustificationType(juce::Justification::centred);
    presetBox.onChange = [this]()
    {
        if (updatingPresetBox)
            return;
        const int id = presetBox.getSelectedId();
        if (id >= 2)
            processorRef.loadFactoryPreset(id - 2);
    };
    addAndMakeVisible(presetBox);

    slotAButton.setClickingTogglesState(false);
    slotBButton.setClickingTogglesState(false);
    slotAButton.onClick = [this]() { processorRef.selectSlot(false); refreshHeaderState(); };
    slotBButton.onClick = [this]() { processorRef.selectSlot(true); refreshHeaderState(); };
    copySlotButton.onClick = [this]() { processorRef.copyActiveSlotToOther(); };
    resetButton.onClick = [this]() { processorRef.resetAllIntentions(); refreshHeaderState(); };
    addAndMakeVisible(slotAButton);
    addAndMakeVisible(slotBButton);
    addAndMakeVisible(copySlotButton);
    addAndMakeVisible(resetButton);

    themeButton.onClick = [this]()
    {
        const bool nextDark = !processorRef.isDarkMode();
        processorRef.setDarkMode(nextDark);
        applyTheme(nextDark);
    };
    addAndMakeVisible(themeButton);

    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processorRef.getAPVTS(), makeit::kBypassParamId, bypassButton);
    addAndMakeVisible(bypassButton);

    addAndMakeVisible(signalDisplay);

    const auto& infos = makeit::getIntentionInfos();
    for (int i = 0; i < makeit::kNumIntentions; ++i)
    {
        const int idx = static_cast<int>(kSignalFlowOrder[static_cast<size_t>(i)]);
        strips[static_cast<size_t>(i)] = std::make_unique<IntentionStrip>(
            infos[static_cast<size_t>(idx)], processorRef.getAPVTS());
        addAndMakeVisible(*strips[static_cast<size_t>(i)]);
    }

    applyTheme(processorRef.isDarkMode());

    setResizable(true, true);
    setResizeLimits(880, 560, 1440, 900);
    setSize(1000, 620);

    refreshHeaderState();
    startTimerHz(30);
}

MakeitAudioProcessorEditor::~MakeitAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void MakeitAudioProcessorEditor::applyTheme(bool dark)
{
    palette = dark ? ThemePalette::dark() : ThemePalette::light();
    lookAndFeel.applyTheme(palette);
    sendLookAndFeelChange();

    signalDisplay.setTheme(palette);
    themeButton.setTheme(palette);
    bypassButton.setTheme(palette);

    for (auto& s : strips)
        if (s) s->setTheme(palette);

    repaint();
}

void MakeitAudioProcessorEditor::stepPreset(int delta)
{
    const int numPresets = static_cast<int>(makeit::getFactoryPresets().size());
    int cur = processorRef.detectMatchingPreset();
    if (cur < 0)
        cur = (delta > 0) ? 0 : (numPresets - 1);
    else
        cur = (cur + delta + numPresets) % numPresets;

    processorRef.loadFactoryPreset(cur);
    refreshHeaderState();
}

void MakeitAudioProcessorEditor::refreshHeaderState()
{
    const bool isB = processorRef.isSlotB();
    slotAButton.setToggleState(!isB, juce::dontSendNotification);
    slotBButton.setToggleState(isB, juce::dontSendNotification);

    const int matched = processorRef.detectMatchingPreset();
    const int desiredId = (matched >= 0) ? (matched + 2) : 1;
    if (presetBox.getSelectedId() != desiredId)
    {
        updatingPresetBox = true;
        presetBox.setSelectedId(desiredId, juce::dontSendNotification);
        updatingPresetBox = false;
    }

    const bool bypassed = bypassButton.getToggleState();
    for (auto& s : strips)
        s->setBypassedVisual(bypassed);
}

void MakeitAudioProcessorEditor::timerCallback()
{
    const float inL = processorRef.getInputLevel(0);
    const float inR = processorRef.getInputLevel(1);
    const float outL = processorRef.getOutputLevel(0);
    const float outR = processorRef.getOutputLevel(1);

    processorRef.copyScopeSamples(scopeScratch);
    float sum = 0.0f;
    for (const auto& s : strips)
        sum += s->getCurrentValue();

    signalDisplay.updateTelemetry(scopeScratch, sum / 3.0f, inL, inR, outL, outR, bypassButton.getToggleState());

    if (palette.isDark != processorRef.isDarkMode())
        applyTheme(processorRef.isDarkMode());

    refreshHeaderState();
}

// Exact vector reproduction of the user's MAKEIT SVG wordmark (viewBox -8 -8 572 116)
void MakeitAudioProcessorEditor::drawMakeitWordmark(juce::Graphics& g, juce::Rectangle<float> bounds) const
{
    constexpr float vbX = -8.0f, vbY = -8.0f, vbW = 572.0f, vbH = 116.0f;
    const float scale = std::min(bounds.getWidth() / vbW, bounds.getHeight() / vbH);
    const float ox = bounds.getX() - vbX * scale;
    const float oy = bounds.getCentreY() - (vbH * 0.5f + vbY) * scale;

    auto pt = [&](float x, float y) -> juce::Point<float> {
        return { ox + x * scale, oy + y * scale };
    };

    juce::Path mainPath;
    mainPath.startNewSubPath(pt(8.75f, 100.0f));
    mainPath.lineTo(pt(8.75f, 6.6f));
    mainPath.lineTo(pt(51.5f, 55.0f));
    mainPath.lineTo(pt(94.25f, 6.6f));
    mainPath.lineTo(pt(94.25f, 100.0f));

    mainPath.startNewSubPath(pt(134.0f, 100.0f));
    mainPath.lineTo(pt(169.0f, 6.6f));
    mainPath.lineTo(pt(204.0f, 100.0f));
    mainPath.startNewSubPath(pt(145.2f, 70.0f));
    mainPath.lineTo(pt(192.8f, 70.0f));

    mainPath.startNewSubPath(pt(244.75f, 0.0f));
    mainPath.lineTo(pt(244.75f, 100.0f));
    mainPath.startNewSubPath(pt(300.0f, 0.0f));
    mainPath.lineTo(pt(247.0f, 50.0f));
    mainPath.lineTo(pt(300.0f, 100.0f));

    mainPath.startNewSubPath(pt(340.0f, 2.75f));
    mainPath.lineTo(pt(400.0f, 2.75f));
    mainPath.startNewSubPath(pt(340.0f, 50.0f));
    mainPath.lineTo(pt(400.0f, 50.0f));
    mainPath.startNewSubPath(pt(340.0f, 97.25f));
    mainPath.lineTo(pt(400.0f, 97.25f));

    mainPath.startNewSubPath(pt(484.0f, 2.75f));
    mainPath.lineTo(pt(552.0f, 2.75f));
    mainPath.startNewSubPath(pt(518.0f, 2.75f));
    mainPath.lineTo(pt(518.0f, 100.0f));

    juce::Path iPath;
    iPath.startNewSubPath(pt(442.0f, 0.0f));
    iPath.lineTo(pt(442.0f, 100.0f));

    const float sw = std::max(1.4f, 5.5f * scale);
    juce::PathStrokeType stroke(sw, juce::PathStrokeType::mitered, juce::PathStrokeType::butt);

    g.setColour(palette.text);
    g.strokePath(mainPath, stroke);

    // Subtle LED glow on the signature red 'I'
    g.setColour(palette.accent.withAlpha(0.28f));
    g.strokePath(iPath, juce::PathStrokeType(sw * 2.4f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
    g.setColour(palette.accent);
    g.strokePath(iPath, stroke);
}

void MakeitAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(palette.bg);

    //--- 1. Photorealistic Chamfered Anodized Aluminum Hardware Chassis ---
    const auto outerRim = getLocalBounds().toFloat().reduced(5.0f);

    // Machined metallic chamfered outer bezel (bright top-left light catch -> deep shadow bottom-right)
    juce::ColourGradient bezelGrad(
        palette.isDark ? juce::Colour(0xff4c515f) : juce::Colour(0xffffffff), outerRim.getX(), outerRim.getY(),
        palette.isDark ? juce::Colour(0xff0b0c10) : juce::Colour(0xff9aa2b2), outerRim.getRight(), outerRim.getBottom(), false);
    bezelGrad.addColour(0.28, palette.isDark ? juce::Colour(0xff252831) : juce::Colour(0xffdce1ea));
    g.setGradientFill(bezelGrad);
    g.fillRoundedRectangle(outerRim, 16.0f);

    // Subtle warm crimson studio rim bounce on the left edge (matching the hardware render!)
    if (palette.isDark)
    {
        juce::ColourGradient leftBounce(palette.accent.withAlpha(0.18f), outerRim.getX(), outerRim.getY() + 18.0f,
                                        juce::Colours::transparentBlack, outerRim.getX() + 18.0f, outerRim.getY() + 140.0f, false);
        g.setGradientFill(leftBounce);
        g.fillRoundedRectangle(outerRim, 16.0f);
    }

    // Main Satin Bead-Blasted Anodized Faceplate inset 2px inside chamfer
    const auto panel = outerRim.reduced(2.0f);
    juce::ColourGradient faceGrad(
        palette.isDark ? juce::Colour(0xff23252d) : juce::Colour(0xfff5f7fb), panel.getX(), panel.getY(),
        palette.isDark ? juce::Colour(0xff101116) : juce::Colour(0xffdde2ec), panel.getRight(), panel.getBottom(), false);
    faceGrad.addColour(0.45, palette.panel);
    g.setGradientFill(faceGrad);
    g.fillRoundedRectangle(panel, 14.0f);

    // Subtle micro-beadblasted anodized aluminum texture overlay
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(panel, 14.0f);
        g.reduceClipRegion(clip);
        g.setTiledImageFill(getAnodizedGrainTile(), 0, 0, palette.isDark ? 0.55f : 0.30f);
        g.fillRect(panel);
    }

    // Crisp 1px top specular bevel along faceplate edge
    g.setColour(palette.highlight);
    g.drawLine(panel.getX() + 14.0f, panel.getY() + 0.8f, panel.getRight() - 14.0f, panel.getY() + 0.8f, 1.1f);

    //--- 2. Header: Exact MAKEIT Wordmark + Green Active LED + Recessed Preset Well ---
    drawMakeitWordmark(g, brandRect.toFloat());

    const bool bypassed = bypassButton.getToggleState();
    const float ledX = static_cast<float>(brandRect.getRight()) + 16.0f;
    const float ledY = static_cast<float>(brandRect.getCentreY());
    if (!bypassed)
    {
        g.setColour(palette.statusGreen.withAlpha(0.32f));
        g.fillEllipse(ledX - 5.5f, ledY - 5.5f, 11.0f, 11.0f);
        g.setColour(palette.statusGreen);
        g.fillEllipse(ledX - 2.6f, ledY - 2.6f, 5.2f, 5.2f);
        g.setColour(juce::Colours::white.withAlpha(0.75f));
        g.fillEllipse(ledX - 1.0f, ledY - 1.1f, 2.0f, 2.0f);
    }
    else
    {
        g.setColour(palette.muted);
        g.fillEllipse(ledX - 2.6f, ledY - 2.6f, 5.2f, 5.2f);
    }

    g.setColour(bypassed ? palette.muted : palette.label);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText(bypassed ? "BYPASSED" : "ACTIVE",
               juce::Rectangle<float>(ledX + 7.0f, ledY - 8.0f, 68.0f, 16.0f),
               juce::Justification::centredLeft);

    // Recessed machined LCD Preset Well
    if (!presetWellRect.isEmpty())
    {
        const auto well = presetWellRect.toFloat();
        g.setColour(palette.isDark ? juce::Colour(0xff0b0c10) : palette.well);
        g.fillRoundedRectangle(well, 6.5f);
        g.setColour(juce::Colours::black.withAlpha(palette.isDark ? 0.80f : 0.22f));
        g.drawRoundedRectangle(well.reduced(0.5f), 6.5f, 1.0f);
        g.setColour(palette.highlight.withAlpha(palette.isDark ? 0.14f : 0.85f));
        g.drawLine(well.getX() + 6.0f, well.getBottom() + 0.6f, well.getRight() - 6.0f, well.getBottom() + 0.6f, 1.0f);
    }

    //--- 3. Recessed Machined Control Bay Well (TONE | BODY | DYNAMICS | SPACE) ---
    if (!controlWellRect.isEmpty())
    {
        const auto cw = controlWellRect.toFloat();
        juce::ColourGradient wellGrad(
            palette.isDark ? juce::Colour(0xff101116) : juce::Colour(0xffd9dee8), cw.getX(), cw.getY(),
            palette.isDark ? juce::Colour(0xff15171d) : juce::Colour(0xffe6eaf2), cw.getX(), cw.getBottom(), false);
        g.setGradientFill(wellGrad);
        g.fillRoundedRectangle(cw, 11.0f);

        // Top-left recessed inner shadow + bottom-right bright metallic rim
        g.setColour(juce::Colours::black.withAlpha(palette.isDark ? 0.72f : 0.22f));
        g.drawRoundedRectangle(cw.reduced(0.5f), 11.0f, 1.2f);
        g.setColour(palette.highlight.withAlpha(palette.isDark ? 0.14f : 0.90f));
        g.drawLine(cw.getX() + 12.0f, cw.getBottom() + 0.7f, cw.getRight() - 12.0f, cw.getBottom() + 0.7f, 1.0f);

        // Engraved column headers & vertical hairline dividers
        g.setFont(juce::Font(10.0f, juce::Font::bold));
        for (int c = 0; c < 4; ++c)
        {
            const auto& gr = groupRects[static_cast<size_t>(c)];
            g.setColour(palette.muted.brighter(palette.isDark ? 0.12f : 0.0f));
            g.drawText(kGroupTitles[static_cast<size_t>(c)],
                       gr.getX(), gr.getY(), gr.getWidth(), 18,
                       juce::Justification::centredLeft);

            // Hairline engraved groove under header
            g.setColour(palette.divider.withAlpha(0.55f));
            g.drawHorizontalLine(gr.getY() + 22, static_cast<float>(gr.getX()), static_cast<float>(gr.getRight()));

            if (c < 3)
            {
                const int divX = (gr.getRight() + groupRects[static_cast<size_t>(c + 1)].getX()) / 2;
                g.setColour(juce::Colours::black.withAlpha(palette.isDark ? 0.55f : 0.10f));
                g.drawVerticalLine(divX - 1, cw.getY() + 14.0f, cw.getBottom() - 14.0f);
                g.setColour(palette.divider.withAlpha(0.60f));
                g.drawVerticalLine(divX, cw.getY() + 14.0f, cw.getBottom() - 14.0f);
            }
        }
    }

    //--- 4. Footer: Official Nouita Brand Mark ---
    if (nouitaWordmark.isValid() && !nouitaRect.isEmpty())
    {
        g.drawImageWithin(nouitaWordmark,
                          nouitaRect.getX(), nouitaRect.getY(),
                          nouitaRect.getWidth(), nouitaRect.getHeight(),
                          juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid);
    }
}

void MakeitAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(24, 16);

    //--- Header Strip ---
    auto header = area.removeFromTop(36);
    brandRect = header.removeFromLeft(116).withSizeKeepingCentre(116, 24);

    bypassButton.setBounds(header.removeFromRight(30).withSizeKeepingCentre(30, 30));
    header.removeFromRight(8);
    themeButton.setBounds(header.removeFromRight(28).withSizeKeepingCentre(28, 26));
    header.removeFromRight(10);
    resetButton.setBounds(header.removeFromRight(54).withSizeKeepingCentre(54, 26));
    header.removeFromRight(6);
    copySlotButton.setBounds(header.removeFromRight(46).withSizeKeepingCentre(46, 26));
    header.removeFromRight(6);
    slotBButton.setBounds(header.removeFromRight(26).withSizeKeepingCentre(26, 26));
    header.removeFromRight(3);
    slotAButton.setBounds(header.removeFromRight(26).withSizeKeepingCentre(26, 26));

    presetWellRect = getLocalBounds().withTop(18).withHeight(30).withSizeKeepingCentre(250, 28);
    auto pIn = presetWellRect.reduced(3, 2);
    prevPresetButton.setBounds(pIn.removeFromLeft(26));
    nextPresetButton.setBounds(pIn.removeFromRight(26));
    presetBox.setBounds(pIn);

    //--- Footer Strip ---
    auto footer = area.removeFromBottom(26);
    nouitaRect = footer.removeFromLeft(90).withSizeKeepingCentre(90, 22);

    //--- Glossy Recessed OLED Display ---
    area.removeFromTop(14);
    signalDisplay.setBounds(area.removeFromTop(148));

    //--- Recessed Machined Control Bay (4 columns x 3 rows) ---
    area.removeFromTop(14);
    area.removeFromBottom(8);
    controlWellRect = area;

    auto inner = controlWellRect.reduced(18, 16);
    constexpr int cols = 4;
    constexpr int colGap = 28;
    const int colW = (inner.getWidth() - colGap * (cols - 1)) / cols;

    for (int c = 0; c < cols; ++c)
    {
        auto colRect = juce::Rectangle<int>(inner.getX() + c * (colW + colGap), inner.getY(), colW, inner.getHeight());
        groupRects[static_cast<size_t>(c)] = colRect;

        auto rowsArea = colRect.withTrimmedTop(32);
        const int rowH = rowsArea.getHeight() / 3;
        for (int r = 0; r < 3; ++r)
        {
            const int idx = c * 3 + r;
            auto slot = rowsArea.removeFromTop(rowH).withSizeKeepingCentre(colW, 48);
            strips[static_cast<size_t>(idx)]->setBounds(slot);
        }
    }
}
