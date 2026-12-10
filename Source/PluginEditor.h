#pragma once
#include "PluginProcessor.h"
#include <array>
#include <memory>

class NeonLook : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
};

class ResonanzNoiseAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ResonanzNoiseAudioProcessorEditor (ResonanzNoiseAudioProcessor&);
    ~ResonanzNoiseAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    ResonanzNoiseAudioProcessor& proc;
    NeonLook look;
    struct Knob { juce::Slider s; juce::Label l; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a; };
    std::array<Knob, 11> knobs;
    juce::ToggleButton softClip { "SOFT CLIP" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> softAtt;
    juce::ToggleButton autoThr { "AUTO THRESHOLD" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoAtt;
    float thrDb = -60, envDb = -100;
    float inDb = -100, outDb = -100, gate = 0, lim = 0;
    std::array<float, 200> history {};
    int histPos = 0;
};
