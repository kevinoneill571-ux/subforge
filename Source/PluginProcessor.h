#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP.h"

class SubForgeProcessor : public juce::AudioProcessor
{
public:
    SubForgeProcessor();
    ~SubForgeProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SubForge"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // Metering (read by the editor)
    sf::BandDynamics subDyn, lowDyn;
    kobdsp::FetCompressor fet;
    std::atomic<float> outPeak { 0.0f }, inPeak { 0.0f };

    // Analyzer FIFO: mono input + mono output, single producer / single consumer
    static constexpr int fifoSize = 1 << 15;
    juce::AbstractFifo anaFifo { fifoSize };
    std::vector<float> anaIn, anaOut;

private:
    float p (const char* id) const { return params.at (id)->load(); }
    std::map<std::string, std::atomic<float>*> params; // std::string keys: SSO, no heap allocation on lookup

    std::array<std::array<std::atomic<float>*, 8>, 2> bandRaw {};

    using LR = juce::dsp::LinkwitzRileyFilter<float>;
    LR split1, split2, subAllpass, dryAp1, dryAp2;
    sf::SubHarmonics harmonics;

    juce::AudioBuffer<float> subBuf, lowBuf, upBuf, dryBuf;
    std::vector<float> tmpIn, tmpOut;
    juce::SmoothedValue<float> inGainS, outGainS, mixS, upGainS;

    void pushAnalyzer (const float* in, const float* out, int n);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SubForgeProcessor)
};
