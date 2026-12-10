#pragma once
#include <JuceHeader.h>

class ResonanzNoiseAudioProcessor final : public juce::AudioProcessor
{
public:
    ResonanzNoiseAudioProcessor();
    ~ResonanzNoiseAudioProcessor() override = default;
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Resonanz Noise"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState parameters;
    float getInputLevel() const { return inputLevel.load(); }
    float getOutputLevel() const { return outputLevel.load(); }
    float getReduction() const { return reductionDb.load(); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameters();
    double sr = 44100.0;
    float envelope = 0.0f, noiseFloor = 0.0005f, gateGain = 1.0f;
    float limiterEnvelope = 0.0f, holdCounter = 0.0f;
    std::atomic<float> inputLevel { 0.0f }, outputLevel { 0.0f }, reductionDb { 0.0f };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ResonanzNoiseAudioProcessor)
};
