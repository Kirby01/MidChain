#pragma once
#include <JuceHeader.h>
#include <atomic>

class HighChainAudioProcessor : public juce::AudioProcessor
{
public:
    HighChainAudioProcessor();
    ~HighChainAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MidChain"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState apvts;

    float getSparkMeter() const { return sparkMeter.load(); }

    static constexpr int spectrumBins = 96;
    void copySpectrum (std::array<float, spectrumBins>& inputOut,
                       std::array<float, spectrumBins>& effectOut) const;

private:
    struct ChannelCore
    {
        double prev = 0.0;
        double flip = 1.0;
        double lastIn = 0.0;
        double dcX1 = 0.0, dcY1 = 0.0;
        double lp1 = 0.0, lp2 = 0.0, lp3 = 0.0, lp4 = 0.0;

        void reset()
        {
            prev = 0.0;
            flip = 1.0;
            lastIn = 0.0;
            dcX1 = dcY1 = 0.0;
            lp1 = lp2 = lp3 = lp4 = 0.0;
        }

        double processSubSample (double x)
        {
            flip = -flip;
            const double xf = x * flip;
            const double motion = xf - prev;
            prev = xf;
            return motion;
        }
    };

    ChannelCore coreL, coreR;
    double processChannelSample (double input, ChannelCore& ch, double amount, double focusCoef, double dcCoef);

    double currentSampleRate = 44100.0;
    std::atomic<float> sparkMeter { 0.0f };

    static constexpr int fftOrder = 10;
    static constexpr int fftSize = 1 << fftOrder;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> fftWindow { fftSize, juce::dsp::WindowingFunction<float>::hann, false };
    std::array<float, fftSize> inputFifo {};
    std::array<float, fftSize> effectFifo {};
    int fftWritePos = 0;
    int fftHopCounter = 0;
    static constexpr int fftHopSize = 256; // faster visual refresh than waiting for a full FFT buffer

    std::array<std::atomic<float>, spectrumBins> inputSpectrum {};
    std::array<std::atomic<float>, spectrumBins> effectSpectrum {};

    void pushSpectrumSample (float input, float effect);
    void updateSpectrum();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HighChainAudioProcessor)
};
