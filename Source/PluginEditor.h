#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class ResonanzNoiseAudioProcessorEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ResonanzNoiseAudioProcessorEditor(ResonanzNoiseAudioProcessor&);
    ~ResonanzNoiseAudioProcessorEditor() override = default;
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    struct Knob : juce::Slider
    {
        Knob() { setSliderStyle(juce::Slider:: RotaryHorizontalVerticalDrag); setTextBoxStyle(juce::Slider::TextBoxBelow, false, 76, 20); setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff36e0c2)); setColour(juce::Slider::thumbColourId, juce::Colour(0xfff4f7fa)); setColour(juce::Slider::textBoxTextColourId, juce::Colours::white); setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff202a36)); setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack); }
    };
    ResonanzNoiseAudioProcessor& processor;
    std::array<std::unique_ptr<Knob>, 8> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 8> attachments;
    std::array<juce::String, 8> ids { "threshold", "attack", "release", "hold", "range", "knee", "adapt", "ceiling" };
    std::array<juce::String, 8> labels { "THRESHOLD", "ATTACK", "RELEASE", "HOLD", "RANGE", "SOFT KNEE", "NOISE ADAPT", "SAFETY LIMIT" };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ResonanzNoiseAudioProcessorEditor)
};
