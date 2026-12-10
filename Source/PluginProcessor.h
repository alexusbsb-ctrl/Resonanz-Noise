#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include <algorithm>
#include <cmath>
#include "SpectralDenoiser.h"

// Physical model of the gate: a mass-spring-damper "valve" whose position (0..1)
// is the gain. The detector pushes the valve with a force toward open/closed.
struct GateValve
{
    float pos = 0.0f, vel = 0.0f;
    float process (float target, float stiffness, float damping, float dt)
    {
        const float force = stiffness * (target - pos) - damping * vel;
        vel += force * dt;
        pos += vel * dt;
        if (pos < 0.0f) { pos = 0.0f; vel = 0.0f; }   // mechanical end stops
        if (pos > 1.0f) { pos = 1.0f; vel = 0.0f; }
        return pos;
    }
    void reset() { pos = vel = 0.0f; }
};

class ResonanzNoiseAudioProcessor : public juce::AudioProcessor
{
public:
    ResonanzNoiseAudioProcessor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Resonanz Noise"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> meterThr { -45.0f }, meterEnv { -100.0f };
    std::atomic<float> meterIn { -100.0f }, meterOut { -100.0f }, meterGate { 0.0f }, meterLimit { 0.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    double sr = 44100.0;
    GateValve valve;
    SpectralDenoiser denoisers[2];
    float floorDb = -40.0f;
    float env = 0.0f, hpState[8] {}, hpPrevX[8] {};
    bool isOpen = false;
    int holdCounter = 0;
    float limGain = 1.0f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ResonanzNoiseAudioProcessor)
};
