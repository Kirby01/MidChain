#include "PluginProcessor.h"
#include "PluginEditor.h"

HighChainAudioProcessor::HighChainAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    for (auto& v : inputSpectrum)  v.store (0.0f);
    for (auto& v : effectSpectrum) v.store (0.0f);
}

juce::AudioProcessorValueTreeState::ParameterLayout HighChainAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterFloat> ("input",  "Input",  juce::NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("spark",  "Drive",  juce::NormalisableRange<float> (0.0f, 10.0f, 0.001f), 4.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("focus",  "Focus",  juce::NormalisableRange<float> (1000.0f, 8000.0f, 1.0f), 6500.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("output", "Output", juce::NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterBool>  ("power",  "Power", true));

    return { params.begin(), params.end() };
}

void HighChainAudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    coreL.reset();
    coreR.reset();
    sparkMeter.store (0.0f);
    fftWritePos = 0;
    fftHopCounter = 0;
    inputFifo.fill (0.0f);
    effectFifo.fill (0.0f);
    for (auto& v : inputSpectrum)  v.store (0.0f);
    for (auto& v : effectSpectrum) v.store (0.0f);
}

bool HighChainAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

double HighChainAudioProcessor::processChannelSample (double input, ChannelCore& ch, double amount, double focusCoef, double dcCoef)
{
    // True HighChain core: midpoint + current sample, both through the same flip/difference state.
    const double xA = 0.5 * (ch.lastIn + input);
    const double xB = input;
    ch.lastIn = input;

    const double motionA = ch.processSubSample (xA);
    const double yA = xA + motionA * amount;

    const double motionB = ch.processSubSample (xB);
    const double yB = xB + motionB * amount;

    const double highChainOut = 0.5 * (yA + yB);
    const double delta = highChainOut - input;

    // MidChain focus stage: 4-pole low-pass on the wet delta only.
    ch.lp1 = delta + focusCoef * (ch.lp1 - delta);
    ch.lp2 = ch.lp1 + focusCoef * (ch.lp2 - ch.lp1);
    ch.lp3 = ch.lp2 + focusCoef * (ch.lp3 - ch.lp2);
    ch.lp4 = ch.lp3 + focusCoef * (ch.lp4 - ch.lp3);

    const double y = input + ch.lp4;

    const double dcOut = y - ch.dcX1 + dcCoef * ch.dcY1;
    ch.dcX1 = y;
    ch.dcY1 = dcOut;
    return dcOut;
}

void HighChainAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    const bool powerOn = apvts.getRawParameterValue ("power")->load() > 0.5f;

    if (! powerOn)
    {
        sparkMeter.store (sparkMeter.load() * 0.90f);
        return;
    }

    const double inGain  = juce::Decibels::decibelsToGain ((double) apvts.getRawParameterValue ("input")->load());
    const double outGain = juce::Decibels::decibelsToGain ((double) apvts.getRawParameterValue ("output")->load());
    const double spark   = (double) apvts.getRawParameterValue ("spark")->load();
    const double focusHz = (double) apvts.getRawParameterValue ("focus")->load();

    // ReaJS test used a maximum around 2; MidChain boosts that to about 12 at full Drive.
    const double amount  = spark * 1.2;
    const double focusCoef = std::exp (-2.0 * juce::MathConstants<double>::pi * focusHz / currentSampleRate);
    const double dcCoef  = std::exp (-2.0 * juce::MathConstants<double>::pi * 10.0 / currentSampleRate);

    double blockMeter = 0.0;

    for (int i = 0; i < numSamples; ++i)
    {
        const double inL = buffer.getSample (0, i) * inGain;
        const double inR = (numChannels > 1 ? buffer.getSample (1, i) : inL) * inGain;

        const double dcOutL = processChannelSample (inL, coreL, amount, focusCoef, dcCoef);
        const double dcOutR = (numChannels > 1) ? processChannelSample (inR, coreR, amount, focusCoef, dcCoef) : dcOutL;

        blockMeter = juce::jmax (blockMeter, std::abs (dcOutL - inL));
        if (numChannels > 1)
            blockMeter = juce::jmax (blockMeter, std::abs (dcOutR - inR));

        const double outL = dcOutL * outGain;
        const double outR = dcOutR * outGain;

        buffer.setSample (0, i, (float) outL);
        if (numChannels > 1)
            buffer.setSample (1, i, (float) outR);

        // Feed the analyser with the real audio waveform, not rectified abs() audio.
        // Rectifying before the FFT creates broadband artefacts and makes the whole display move.
        const float monoIn = (float) (0.5 * (inL + inR));
        const float monoEffect = (float) (0.5 * ((dcOutL - inL) + (dcOutR - inR)));
        pushSpectrumSample (monoIn, monoEffect);
    }

    const float meterTarget = juce::jlimit (0.0f, 1.0f, (float) (blockMeter * 5.0));
    const float oldMeter = sparkMeter.load();
    sparkMeter.store (juce::jmax (meterTarget, oldMeter * 0.92f));
}


void HighChainAudioProcessor::pushSpectrumSample (float input, float effect)
{
    inputFifo[(size_t) fftWritePos] = input;
    effectFifo[(size_t) fftWritePos] = effect;

    ++fftWritePos;
    if (fftWritePos >= fftSize)
        fftWritePos = 0;

    // Update the analyser several times per FFT window so the knob feels connected.
    ++fftHopCounter;
    if (fftHopCounter >= fftHopSize)
    {
        fftHopCounter = 0;
        updateSpectrum();
    }
}

void HighChainAudioProcessor::updateSpectrum()
{
    std::array<float, fftSize * 2> inData {};
    std::array<float, fftSize * 2> fxData {};

    // Re-order the circular FIFO so the FFT always sees the newest continuous window.
    for (int i = 0; i < fftSize; ++i)
    {
        const int idx = (fftWritePos + i) & (fftSize - 1);
        inData[(size_t) i] = inputFifo[(size_t) idx];
        fxData[(size_t) i] = effectFifo[(size_t) idx] * 10.0f; // lift true wet-dry delta so it is easy to see
    }

    fftWindow.multiplyWithWindowingTable (inData.data(), fftSize);
    fftWindow.multiplyWithWindowingTable (fxData.data(), fftSize);

    fft.performFrequencyOnlyForwardTransform (inData.data());
    fft.performFrequencyOnlyForwardTransform (fxData.data());

    const float nyquist = (float) currentSampleRate * 0.5f;
    const float minHz = 20.0f;
    const float maxHz = juce::jmin (22000.0f, nyquist);
    const float logMin = std::log (minHz);
    const float logMax = std::log (maxHz);

    for (int b = 0; b < spectrumBins; ++b)
    {
        const float t0 = (float) b / (float) spectrumBins;
        const float t1 = (float) (b + 1) / (float) spectrumBins;
        const float hz0 = std::exp (logMin + (logMax - logMin) * t0);
        const float hz1 = std::exp (logMin + (logMax - logMin) * t1);

        int bin0 = juce::jlimit (1, fftSize / 2 - 1, (int) std::floor (hz0 * (float) fftSize / (float) currentSampleRate));
        int bin1 = juce::jlimit (bin0 + 1, fftSize / 2,     (int) std::ceil  (hz1 * (float) fftSize / (float) currentSampleRate));

        float inPeak = 0.0f;
        float fxPeak = 0.0f;
        for (int k = bin0; k <= bin1; ++k)
        {
            inPeak = juce::jmax (inPeak, inData[(size_t) k]);
            fxPeak = juce::jmax (fxPeak, fxData[(size_t) k]);
        }

        auto toNorm = [] (float mag)
        {
            const float db = juce::Decibels::gainToDecibels (mag / 128.0f + 1.0e-8f);
            return juce::jlimit (0.0f, 1.0f, (db + 84.0f) / 84.0f);
        };

        const float oldIn = inputSpectrum[(size_t) b].load();
        const float oldFx = effectSpectrum[(size_t) b].load();
        const float ni = toNorm (inPeak);
        const float nf = toNorm (fxPeak);

        // Faster smoothing: less lag when Drive moves, but still stable enough for an LCD look.
        inputSpectrum[(size_t) b].store  (oldIn * 0.55f + ni * 0.45f);
        effectSpectrum[(size_t) b].store (oldFx * 0.45f + nf * 0.55f);
    }
}

void HighChainAudioProcessor::copySpectrum (std::array<float, spectrumBins>& inputOut,
                                            std::array<float, spectrumBins>& effectOut) const
{
    for (int i = 0; i < spectrumBins; ++i)
    {
        inputOut[(size_t) i]  = inputSpectrum[(size_t) i].load();
        effectOut[(size_t) i] = effectSpectrum[(size_t) i].load();
    }
}

void HighChainAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void HighChainAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* HighChainAudioProcessor::createEditor()
{
    return new HighChainAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HighChainAudioProcessor();
}
