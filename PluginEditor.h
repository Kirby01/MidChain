#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class HighChainAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private juce::Timer
{
public:
    explicit HighChainAudioProcessorEditor (HighChainAudioProcessor&);
    ~HighChainAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class HardwareKnobLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                               float sliderPosProportional, float rotaryStartAngle,
                               float rotaryEndAngle, juce::Slider&) override;

        juce::Label* createSliderTextBox (juce::Slider&) override;
    };

    class PowerSwitch : public juce::ToggleButton
    {
    public:
        void paintButton (juce::Graphics&, bool shouldDrawButtonAsHighlighted,
                          bool shouldDrawButtonAsDown) override;
    };

    HighChainAudioProcessor& audioProcessor;
    HardwareKnobLookAndFeel knobLook;

    juce::Slider inputSlider, driveSlider, focusSlider, outputSlider;
    PowerSwitch powerSwitch;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SliderAttachment> inputAttachment, driveAttachment, focusAttachment, outputAttachment;
    std::unique_ptr<ButtonAttachment> powerAttachment;

    float lcdPhase = 0.0f;
    std::array<float, HighChainAudioProcessor::spectrumBins> inputBins {};
    std::array<float, HighChainAudioProcessor::spectrumBins> effectBins {};

    void setupSliders();
    void timerCallback() override;

    static juce::String spaced (const juce::String&);

    void drawCase (juce::Graphics&);
    void drawPaintGrain (juce::Graphics&, juce::Rectangle<float> panel);
    void drawCaseHighlights (juce::Graphics&, juce::Rectangle<float> panel);
    void drawLogo (juce::Graphics&);
    void drawSlottedScrew (juce::Graphics&, juce::Point<float> centre, float radius, float slotAngleRadians);
    void drawLed (juce::Graphics&, juce::Rectangle<float> area, bool on);
    void drawLcdSpectrum (juce::Graphics&, juce::Rectangle<float> area, bool powerOn);
    void drawLcdGlassReflection (juce::Graphics&, juce::Rectangle<float> lcd);
    void drawPanelInsetShadow (juce::Graphics&, juce::Rectangle<float> r, float cornerSize);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HighChainAudioProcessorEditor)
};
