#include "PluginEditor.h"

namespace
{
    const juce::Colour steelBlue      (70, 99, 117);
    const juce::Colour steelBlueMid   (58, 83, 99);
    const juce::Colour steelBlueDark  (35, 55, 68);
    const juce::Colour steelEdge      (26, 36, 43);
    const juce::Colour brass          (202, 153, 65);
    const juce::Colour brassDark      (91, 61, 22);
    const juce::Colour darkRed        (92, 18, 25);
    const juce::Colour lcdBack        (164, 184, 133);
    const juce::Colour lcdBackDark    (105, 126, 88);
    const juce::Colour lcdInk         (31, 45, 29);

    constexpr float pi = juce::MathConstants<float>::pi;

    float pseudoNoise (int x, int y)
    {
        int n = x * 374761393 + y * 668265263;
        n = (n ^ (n >> 13)) * 1274126177;
        return (float) ((n ^ (n >> 16)) & 255) / 255.0f;
    }
}

juce::String HighChainAudioProcessorEditor::spaced (const juce::String& s)
{
    juce::String out;

    for (int i = 0; i < s.length(); ++i)
    {
        out << s.substring (i, i + 1);

        if (i != s.length() - 1)
            out << " ";
    }

    return out;
}

HighChainAudioProcessorEditor::HighChainAudioProcessorEditor (HighChainAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setSize (820, 500);

    setupSliders();

    powerSwitch.setButtonText ({});
    powerSwitch.setClickingTogglesState (true);
    addAndMakeVisible (powerSwitch);

    inputAttachment  = std::make_unique<SliderAttachment> (audioProcessor.apvts, "input",  inputSlider);
    driveAttachment  = std::make_unique<SliderAttachment> (audioProcessor.apvts, "spark",  driveSlider);
    focusAttachment  = std::make_unique<SliderAttachment> (audioProcessor.apvts, "focus",  focusSlider);
    outputAttachment = std::make_unique<SliderAttachment> (audioProcessor.apvts, "output", outputSlider);
    powerAttachment  = std::make_unique<ButtonAttachment> (audioProcessor.apvts, "power",  powerSwitch);

    startTimerHz (60);
}

HighChainAudioProcessorEditor::~HighChainAudioProcessorEditor()
{
    inputSlider.setLookAndFeel (nullptr);
    driveSlider.setLookAndFeel (nullptr);
    focusSlider.setLookAndFeel (nullptr);
    outputSlider.setLookAndFeel (nullptr);
}

void HighChainAudioProcessorEditor::setupSliders()
{
    auto setupKnob = [&] (juce::Slider& slider)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setRotaryParameters (pi * 1.18f, pi * 2.82f, true);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setLookAndFeel (&knobLook);
        addAndMakeVisible (slider);
    };

    setupKnob (inputSlider);
    setupKnob (driveSlider);
    setupKnob (focusSlider);
    setupKnob (outputSlider);
}

void HighChainAudioProcessorEditor::timerCallback()
{
    lcdPhase += 0.040f;

    if (lcdPhase > juce::MathConstants<float>::twoPi)
        lcdPhase -= juce::MathConstants<float>::twoPi;

    repaint();
}

void HighChainAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (13, 15, 17));

    drawCase (g);

    const bool powerOn = powerSwitch.getToggleState();

    drawLogo (g);
    drawLed (g, juce::Rectangle<float> (124.0f, 134.0f, 17.0f, 17.0f), powerOn);
    g.setFont (juce::Font (15.0f, juce::Font::bold));
    g.setColour (juce::Colour (18, 22, 25).withAlpha (0.72f));

    auto drawKnobLabel = [&] (const juce::Slider& slider, const juce::String& text)
    {
        auto r = slider.getBounds().toFloat();
        g.drawText (text, r.getX() - 10.0f, r.getBottom() + 4.0f, r.getWidth() + 20.0f, 22.0f,
                    juce::Justification::centred);
    };

    drawKnobLabel (inputSlider,  "INPUT");
    drawKnobLabel (driveSlider,  "DRIVE");
    drawKnobLabel (focusSlider,  "FOCUS");
    drawKnobLabel (outputSlider, "OUTPUT");
}

void HighChainAudioProcessorEditor::resized()
{
    powerSwitch.setBounds (44, 206, 68, 108);

    const int knob = 134;
    inputSlider .setBounds (205, 155, knob, knob);
    driveSlider .setBounds (405, 155, knob, knob);
    focusSlider .setBounds (205, 320, knob, knob);
    outputSlider.setBounds (405, 320, knob, knob);
}

void HighChainAudioProcessorEditor::drawCase (juce::Graphics& g)
{
    auto shadow = getLocalBounds().toFloat().reduced (20.0f);
    auto panel  = getLocalBounds().toFloat().reduced (24.0f, 21.0f);

    g.setColour (juce::Colours::black.withAlpha (0.52f));
    g.fillRoundedRectangle (shadow.translated (0.0f, 9.0f), 34.0f);

    juce::ColourGradient outer (steelBlue.brighter (0.17f), panel.getX(), panel.getY(),
                                steelBlueDark.darker (0.12f), panel.getRight(), panel.getBottom(), false);
    g.setGradientFill (outer);
    g.fillRoundedRectangle (panel, 34.0f);

    drawPaintGrain (g, panel);
    drawCaseHighlights (g, panel);

    // Subtle raised front plate, like painted steel wrapped over a case.
    auto inner = panel.reduced (12.0f);
    g.setColour (juce::Colours::white.withAlpha (0.045f));
    g.drawRoundedRectangle (inner, 27.0f, 1.1f);
    g.setColour (juce::Colours::black.withAlpha (0.26f));
    g.drawRoundedRectangle (panel.reduced (2.0f), 32.0f, 2.2f);

    // Slight dark edge at the bottom gives the panel thickness.
    g.setColour (steelEdge.withAlpha (0.40f));
    g.fillRoundedRectangle (panel.withTrimmedTop (panel.getHeight() - 18.0f), 20.0f);

    // Slotted brass screws: one single horizontal-style blade, not Phillips.
    drawSlottedScrew (g, { 61.0f, 57.0f }, 13.5f, -0.03f);
    drawSlottedScrew (g, { 759.0f, 57.0f }, 13.5f, 0.06f);
    drawSlottedScrew (g, { 61.0f, 443.0f }, 13.5f, 0.04f);
    drawSlottedScrew (g, { 759.0f, 443.0f }, 13.5f, -0.05f);
}

void HighChainAudioProcessorEditor::drawPaintGrain (juce::Graphics& g, juce::Rectangle<float> panel)
{
    g.saveState();
    g.reduceClipRegion (panel.toNearestInt());

    for (int y = (int) panel.getY() + 7; y < (int) panel.getBottom() - 7; y += 5)
    {
        const float n = pseudoNoise (y, y * 3);
        const float a = 0.018f + n * 0.030f;
        g.setColour ((n > 0.50f ? juce::Colours::white : juce::Colours::black).withAlpha (a));
        g.drawLine (panel.getX() + 18.0f, (float) y,
                    panel.getRight() - 18.0f, (float) y + std::sin ((float) y * 0.05f) * 0.8f,
                    0.55f);
    }

    // Tiny random chips/scratches in the paint.
    for (int i = 0; i < 70; ++i)
    {
        const float x = panel.getX() + 25.0f + pseudoNoise (i * 17, i * 31) * (panel.getWidth() - 50.0f);
        const float y = panel.getY() + 25.0f + pseudoNoise (i * 43, i * 19) * (panel.getHeight() - 50.0f);
        const float len = 3.0f + pseudoNoise (i * 11, i * 7) * 14.0f;
        const float a = 0.025f + pseudoNoise (i * 5, i * 23) * 0.055f;

        g.setColour (juce::Colours::white.withAlpha (a));
        g.drawLine (x, y, x + len, y + std::sin (x * 0.12f) * 1.2f, 0.7f);
    }

    g.restoreState();
}

void HighChainAudioProcessorEditor::drawCaseHighlights (juce::Graphics& g, juce::Rectangle<float> panel)
{
    juce::ColourGradient topLight (juce::Colours::white.withAlpha (0.16f), panel.getX(), panel.getY(),
                                   juce::Colours::transparentWhite, panel.getX(), panel.getY() + 85.0f, false);
    g.setGradientFill (topLight);
    g.fillRoundedRectangle (panel.reduced (3.0f).withTrimmedBottom (panel.getHeight() * 0.55f), 31.0f);

    juce::ColourGradient sideShade (juce::Colours::black.withAlpha (0.22f), panel.getX(), panel.getY(),
                                    juce::Colours::transparentBlack, panel.getX() + 95.0f, panel.getY(), false);
    g.setGradientFill (sideShade);
    g.fillRoundedRectangle (panel.reduced (3.0f), 31.0f);

    juce::ColourGradient rightShade (juce::Colours::transparentBlack, panel.getRight() - 120.0f, panel.getY(),
                                     juce::Colours::black.withAlpha (0.18f), panel.getRight(), panel.getY(), false);
    g.setGradientFill (rightShade);
    g.fillRoundedRectangle (panel.reduced (3.0f), 31.0f);
}

void HighChainAudioProcessorEditor::drawLogo (juce::Graphics& g)
{
    auto title = juce::Rectangle<float> (0.0f, 55.0f, (float) getWidth(), 42.0f);

    g.setFont (juce::Font (31.0f, juce::Font::bold));
    g.setColour (juce::Colours::black.withAlpha (0.22f));
    g.drawText (spaced ("MIDCHAIN"), title.translated (1.4f, 2.0f), juce::Justification::centred);

    g.setColour (darkRed);
    g.drawText (spaced ("MIDCHAIN"), title, juce::Justification::centred);
}

void HighChainAudioProcessorEditor::drawPanelInsetShadow (juce::Graphics& g, juce::Rectangle<float> r, float cornerSize)
{
    g.setColour (juce::Colours::black.withAlpha (0.30f));
    g.fillRoundedRectangle (r.expanded (4.0f).translated (0.0f, 3.0f), cornerSize + 5.0f);

    g.setColour (juce::Colours::white.withAlpha (0.055f));
    g.drawRoundedRectangle (r.expanded (1.0f), cornerSize + 1.0f, 1.0f);
}

void HighChainAudioProcessorEditor::drawSlottedScrew (juce::Graphics& g, juce::Point<float> centre, float radius, float slotAngleRadians)
{
    juce::Rectangle<float> r (centre.x - radius, centre.y - radius,
                              radius * 2.0f, radius * 2.0f);

    g.setColour (juce::Colours::black.withAlpha (0.28f));
    g.fillEllipse (r.translated (1.8f, 2.8f));

    juce::ColourGradient screw (brass.brighter (0.42f), r.getX(), r.getY(),
                                brassDark, r.getRight(), r.getBottom(), false);
    g.setGradientFill (screw);
    g.fillEllipse (r);

    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.drawEllipse (r, 1.2f);

    // Single slot, like the reference: not a cross/Phillips screw.
    juce::Path slot;
    slot.addRoundedRectangle (-radius * 0.64f, -1.8f, radius * 1.28f, 3.6f, 1.4f);
    slot.applyTransform (juce::AffineTransform::rotation (slotAngleRadians).translated (centre.x, centre.y));

    g.setColour (juce::Colour (62, 39, 15).withAlpha (0.90f));
    g.fillPath (slot);

    g.setColour (juce::Colours::white.withAlpha (0.22f));
    g.drawLine (centre.x - radius * 0.36f, centre.y - radius * 0.46f,
                centre.x + radius * 0.26f, centre.y - radius * 0.50f, 1.0f);
}

void HighChainAudioProcessorEditor::drawLed (juce::Graphics& g, juce::Rectangle<float> area, bool on)
{
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (area.expanded (3.0f).translated (0.0f, 2.0f));

    g.setColour (juce::Colour (28, 20, 18).withAlpha (0.80f));
    g.fillEllipse (area.expanded (2.0f));

    if (on)
    {
        g.setColour (juce::Colour (255, 26, 14).withAlpha (0.18f));
        g.fillEllipse (area.expanded (13.0f));

        g.setColour (juce::Colour (255, 46, 24));
        g.fillEllipse (area);

        juce::ColourGradient shine (juce::Colours::white.withAlpha (0.66f), area.getX(), area.getY(),
                                    juce::Colours::transparentWhite, area.getRight(), area.getBottom(), false);
        g.setGradientFill (shine);
        g.fillEllipse (area.reduced (4.0f).translated (-2.0f, -2.0f));
    }
    else
    {
        g.setColour (juce::Colour (92, 18, 15).withAlpha (0.70f));
        g.fillEllipse (area);
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.drawEllipse (area, 1.0f);
    }
}

void HighChainAudioProcessorEditor::drawLcdGlassReflection (juce::Graphics& g, juce::Rectangle<float> lcd)
{
    juce::ColourGradient top (juce::Colours::white.withAlpha (0.13f), lcd.getX(), lcd.getY(),
                              juce::Colours::transparentWhite, lcd.getX(), lcd.getCentreY(), false);
    g.setGradientFill (top);
    g.fillRoundedRectangle (lcd.reduced (2.0f).withTrimmedBottom (lcd.getHeight() * 0.52f), 8.0f);

    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawLine (lcd.getX() + 16.0f, lcd.getY() + 12.0f, lcd.getRight() - 26.0f, lcd.getY() + 4.0f, 1.2f);
}

void HighChainAudioProcessorEditor::drawLcdSpectrum (juce::Graphics& g, juce::Rectangle<float> area, bool powerOn)
{
    drawPanelInsetShadow (g, area, 16.0f);

    // Dark bevel around the glass.
    g.setColour (juce::Colour (23, 30, 28));
    g.fillRoundedRectangle (area, 15.0f);
    g.setColour (juce::Colours::white.withAlpha (0.045f));
    g.drawRoundedRectangle (area.reduced (1.0f), 14.0f, 1.0f);

    auto lcd = area.reduced (13.0f, 12.0f);

    juce::ColourGradient lcdGrad (powerOn ? lcdBack.brighter (0.06f) : lcdBackDark.darker (0.35f),
                                  lcd.getX(), lcd.getY(),
                                  powerOn ? lcdBack.darker (0.10f) : lcdBackDark.darker (0.55f),
                                  lcd.getX(), lcd.getBottom(), false);
    g.setGradientFill (lcdGrad);
    g.fillRoundedRectangle (lcd, 8.0f);

    g.saveState();
    g.reduceClipRegion (lcd.toNearestInt());

    const auto grid = lcd.reduced (16.0f, 18.0f).withTrimmedBottom (18.0f);
    const auto ink = lcdInk.withAlpha (powerOn ? 0.78f : 0.20f);

    // LCD pixel texture / scanline feel.
    for (int y = (int) lcd.getY() + 2; y < (int) lcd.getBottom() - 2; y += 3)
    {
        g.setColour (lcdInk.withAlpha (powerOn ? 0.030f : 0.020f));
        g.drawHorizontalLine (y, lcd.getX() + 3.0f, lcd.getRight() - 3.0f);
    }

    // Backlight vignette.
    g.setColour (juce::Colours::white.withAlpha (powerOn ? 0.045f : 0.010f));
    g.fillEllipse (lcd.getCentreX() - lcd.getWidth() * 0.43f,
                   lcd.getY() + 12.0f,
                   lcd.getWidth() * 0.86f,
                   lcd.getHeight() * 0.70f);

    // Grid, same monochrome LCD colour.
    g.setColour (ink.withAlpha (powerOn ? 0.20f : 0.07f));
    for (int i = 0; i <= 10; ++i)
    {
        const float x = grid.getX() + grid.getWidth() * (float) i / 10.0f;
        g.drawVerticalLine ((int) std::round (x), grid.getY(), grid.getBottom());
    }

    for (int i = 0; i <= 6; ++i)
    {
        const float y = grid.getY() + grid.getHeight() * (float) i / 6.0f;
        g.drawHorizontalLine ((int) std::round (y), grid.getX(), grid.getRight());
    }

    if (powerOn)
        audioProcessor.copySpectrum (inputBins, effectBins);
    else
    {
        inputBins.fill (0.0f);
        effectBins.fill (0.0f);
    }

    auto makePath = [&] (const std::array<float, HighChainAudioProcessor::spectrumBins>& bins,
                         float lift, float scale, bool effectTrace)
    {
        juce::Path p;

        for (int i = 0; i < HighChainAudioProcessor::spectrumBins; ++i)
        {
            const float t = (float) i / (float) (HighChainAudioProcessor::spectrumBins - 1);
            const float x = grid.getX() + t * grid.getWidth();

            float v = bins[(size_t) i] * scale + lift;

            // Tiny LCD motion prevents dead-looking flat display but doesn't fake broad change.
            if (effectTrace)
                v += std::sin (lcdPhase + t * 8.0f) * 0.004f;

            v = juce::jlimit (0.0f, 1.0f, v);
            const float y = grid.getBottom() - v * grid.getHeight();

            if (i == 0) p.startNewSubPath (x, y);
            else        p.lineTo (x, y);
        }

        return p;
    };

    if (powerOn)
    {
        const float driveVisual = juce::jlimit (0.08f, 1.0f, (float) driveSlider.getValue() / 10.0f);
        auto inPath = makePath (inputBins, 0.015f, 0.78f, false);

        // Effect is true wet-dry delta, not processed output. Extra scaling makes HighChain's top-end work visible.
        auto fxPath = makePath (effectBins, 0.045f, 1.40f + driveVisual * 1.80f, true);

        g.setColour (ink.withAlpha (0.47f));
        g.strokePath (inPath, juce::PathStrokeType (1.0f));

        g.setColour (ink.withAlpha (0.92f));
        g.strokePath (fxPath, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Bottom LCD text only. No INPUT/EFFECT labels.
    g.setFont (juce::Font (10.5f, juce::Font::plain));
    g.setColour (ink.withAlpha (powerOn ? 0.66f : 0.16f));
    g.drawText ("Aural Exciter firmware v1.3",
                lcd.getX() + 12.0f, lcd.getBottom() - 19.0f, 190.0f, 14.0f,
                juce::Justification::left);
    g.drawText ("HarmoniusRecords",
                lcd.getRight() - 178.0f, lcd.getBottom() - 19.0f, 166.0f, 14.0f,
                juce::Justification::right);

    drawLcdGlassReflection (g, lcd);

    g.restoreState();
}

void HighChainAudioProcessorEditor::HardwareKnobLookAndFeel::drawRotarySlider
    (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
     float rotaryStartAngle, float rotaryEndAngle, juce::Slider&)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (3.0f);
    const float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
    auto knob = bounds.withSizeKeepingCentre (size, size).reduced (3.0f);
    const auto centre = knob.getCentre();
    const float radius = knob.getWidth() * 0.5f;
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    // Panel recess / shadow behind the knob.
    g.setColour (juce::Colours::black.withAlpha (0.34f));
    g.fillEllipse (knob.expanded (9.0f).translated (0.0f, 6.0f));
    g.setColour (juce::Colour (22, 29, 33).withAlpha (0.70f));
    g.fillEllipse (knob.expanded (5.0f));

    // Chunky scalloped edge.
    const int teeth = 24;
    juce::Path gear;

    for (int i = 0; i < teeth * 2; ++i)
    {
        const float t = (float) i / (float) (teeth * 2);
        const float a = t * juce::MathConstants<float>::twoPi - juce::MathConstants<float>::halfPi;
        const float rr = radius * ((i & 1) ? 0.94f : 1.03f);
        const float px = centre.x + std::cos (a) * rr;
        const float py = centre.y + std::sin (a) * rr;

        if (i == 0) gear.startNewSubPath (px, py);
        else        gear.lineTo (px, py);
    }

    gear.closeSubPath();

    juce::ColourGradient outer (juce::Colour (36, 38, 40), knob.getX(), knob.getY(),
                                juce::Colour (2, 3, 4), knob.getX(), knob.getBottom(), false);
    g.setGradientFill (outer);
    g.fillPath (gear);

    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.strokePath (gear, juce::PathStrokeType (1.1f));

    // Inner plastic face.
    auto face = knob.reduced (radius * 0.15f);
    juce::ColourGradient faceGrad (juce::Colour (31, 33, 35), face.getX(), face.getY(),
                                   juce::Colour (4, 5, 6), face.getX(), face.getBottom(), false);
    g.setGradientFill (faceGrad);
    g.fillEllipse (face);

    g.setColour (juce::Colours::white.withAlpha (0.055f));
    g.drawEllipse (face.reduced (4.0f), 1.2f);

    // Subtle radial grip marks.
    g.setColour (juce::Colours::white.withAlpha (0.070f));
    for (int i = 0; i < 24; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) i / 24.0f;
        const float r1 = radius * 0.72f;
        const float r2 = radius * 0.91f;
        g.drawLine (centre.x + std::cos (a) * r1, centre.y + std::sin (a) * r1,
                    centre.x + std::cos (a) * r2, centre.y + std::sin (a) * r2, 1.8f);
    }

    // Pointer slot.
    juce::Path pointer;
    pointer.addRoundedRectangle (-2.5f, -radius * 0.62f, 5.0f, radius * 0.30f, 2.2f);
    pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));

    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.strokePath (pointer, juce::PathStrokeType (4.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colours::white.withAlpha (0.84f));
    g.fillPath (pointer);

    // Small top-left shine.
    juce::ColourGradient shine (juce::Colours::white.withAlpha (0.20f),
                                face.getX() + face.getWidth() * 0.20f, face.getY(),
                                juce::Colours::transparentWhite,
                                face.getRight(), face.getBottom(), true);
    g.setGradientFill (shine);
    g.fillEllipse (face.reduced (9.0f));
}

juce::Label* HighChainAudioProcessorEditor::HardwareKnobLookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    auto* label = juce::LookAndFeel_V4::createSliderTextBox (slider);
    label->setJustificationType (juce::Justification::centred);
    label->setFont (juce::Font (14.0f));
    label->setColour (juce::Label::textColourId, juce::Colours::transparentBlack);
    label->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    label->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    return label;
}

void HighChainAudioProcessorEditor::PowerSwitch::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const bool on = getToggleState();
    auto r = getLocalBounds().toFloat().reduced (4.0f);

    g.setColour (juce::Colours::black.withAlpha (0.42f));
    g.fillRoundedRectangle (r.translated (0.0f, 5.0f), 8.0f);

    // Recess.
    g.setColour (juce::Colour (24, 30, 34));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (juce::Colours::white.withAlpha (0.045f));
    g.drawRoundedRectangle (r, 8.0f, 1.0f);

    auto rocker = r.reduced (7.0f, 8.0f);

    juce::Path shape;
    shape.addRoundedRectangle (rocker, 6.0f);

    // 1980s plain black plastic rocker, no symbols/text.
    juce::ColourGradient plastic (on ? juce::Colour (44, 45, 47) : juce::Colour (8, 9, 10),
                                  rocker.getX(), rocker.getY(),
                                  on ? juce::Colour (7, 8, 9) : juce::Colour (50, 51, 53),
                                  rocker.getX(), rocker.getBottom(), false);

    g.setGradientFill (plastic);
    g.fillPath (shape);

    // Rocker tilt impression.
    if (on)
    {
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRoundedRectangle (rocker.withTrimmedBottom (rocker.getHeight() * 0.62f).reduced (2.0f), 5.0f);
        g.setColour (juce::Colours::black.withAlpha (0.32f));
        g.fillRoundedRectangle (rocker.withTrimmedTop (rocker.getHeight() * 0.68f), 4.0f);
    }
    else
    {
        g.setColour (juce::Colours::black.withAlpha (0.36f));
        g.fillRoundedRectangle (rocker.withTrimmedBottom (rocker.getHeight() * 0.72f), 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRoundedRectangle (rocker.withTrimmedTop (rocker.getHeight() * 0.58f).reduced (2.0f), 5.0f);
    }

    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawRoundedRectangle (rocker.reduced (1.0f), 6.0f, 1.0f);

    if (highlighted || down)
    {
        g.setColour (juce::Colours::white.withAlpha (down ? 0.12f : 0.07f));
        g.fillRoundedRectangle (r, 8.0f);
    }
}
