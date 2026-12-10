#include "PluginEditor.h"

ResonanzNoiseAudioProcessorEditor::ResonanzNoiseAudioProcessorEditor(ResonanzNoiseAudioProcessor& p)
 : AudioProcessorEditor(&p), processor(p)
{
    setSize(760, 510);
    setResizable(false, false);
    setWantsKeyboardFocus(false);
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        knobs[i] = std::make_unique<Knob>();
        knobs[i]->setName(labels[i]);
        addAndMakeVisible(*knobs[i]);
        if (processor.parameters.getParameter(ids[i]) != nullptr)
            attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.parameters, ids[i], *knobs[i]);
    }
    startTimerHz(15);
}

void ResonanzNoiseAudioProcessorEditor::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.fillAll(juce::Colour(0xff101720));
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff1b2938), 0, 0, juce::Colour(0xff101720), 760, 510, false));
    g.fillRoundedRectangle(bounds, 18.0f);
    g.setColour(juce::Colour(0xff36e0c2)); g.fillRoundedRectangle(24, 24, 4, 48, 2);
    g.setColour(juce::Colours::white); g.setFont(juce::Font(29.0f, juce::Font::bold)); g.drawText("RESONANZ", 40, 20, 250, 28, juce::Justification::left);
    g.setColour(juce::Colour(0xff36e0c2)); g.setFont(juce::Font(17.0f, juce::Font::bold)); g.drawText("NOISE", 42, 49, 130, 22, juce::Justification::left);
    g.setColour(juce::Colour(0xff8b9aaa)); g.setFont(juce::Font(11.0f)); g.drawText("ADAPTIVE NOISE CONTROL  /  VST3", 40, 77, 280, 18, juce::Justification::left);
    auto meter = [&](int x, const juce::String& title, float value, const juce::String& val)
    {
        g.setColour(juce::Colour(0xff8293a4)); g.setFont(juce::Font(10.0f, juce::Font::bold)); g.drawText(title, x, 119, 130, 16, juce::Justification::left);
        g.setColour(juce::Colour(0xff263442)); g.fillRoundedRectangle((float)x, 139, 190, 8, 4);
        g.setColour(juce::Colour(0xff36e0c2)); g.fillRoundedRectangle((float)x, 139, 190.0f * juce::jlimit(0.0f, 1.0f, value), 8, 4);
        g.setColour(juce::Colours::white); g.setFont(juce::Font(12.0f)); g.drawText(val, x + 195, 132, 72, 20, juce::Justification::right);
    };
    meter(40, "INPUT", processor.getInputLevel() / 1.0f, juce::String(juce::Decibels::gainToDecibels(juce::jmax(processor.getInputLevel(), 1.0e-5f)), 1) + " dB");
    meter(390, "OUTPUT", processor.getOutputLevel() / 1.0f, juce::String(juce::Decibels::gainToDecibels(juce::jmax(processor.getOutputLevel(), 1.0e-5f)), 1) + " dB");
    g.setColour(juce::Colour(0xff202d3a)); g.fillRoundedRectangle(24, 178, 712, 292, 14);
    g.setColour(juce::Colour(0xff36e0c2)); g.setFont(juce::Font(11.0f, juce::Font::bold)); g.drawText("GATE ENGINE", 42, 190, 150, 18, juce::Justification::left);
    g.setColour(juce::Colour(0xff8b9aaa)); g.setFont(juce::Font(10.0f)); g.drawText("GAIN REDUCTION", 555, 190, 110, 18, juce::Justification::right);
    g.setColour(juce::Colours::white); g.setFont(juce::Font(15.0f, juce::Font::bold)); g.drawText(juce::String(processor.getReduction(), 1) + " dB", 665, 187, 54, 22, juce::Justification::right);
    g.setColour(juce::Colour(0xff536577)); g.setFont(juce::Font(9.0f)); g.drawText("ADAPTIVE FLOOR  •  SOFT TRANSITION  •  OUTPUT PROTECTION", 42, 446, 650, 16, juce::Justification::left);
    g.setColour(juce::Colour(0xff9aabba)); g.setFont(juce::Font(9.5f, juce::Font::bold));
    const int x0 = 43, y0 = 213, gapX = 175, gapY = 116;
    for (size_t i = 0; i < labels.size(); ++i)
        g.drawText(labels[i], x0 + ((int)i % 4) * gapX, y0 + ((int)i / 4) * gapY, 150, 13, juce::Justification::centred);
}

void ResonanzNoiseAudioProcessorEditor::resized()
{
    const int x0 = 43, y0 = 225, w = 165, h = 105, gapX = 175, gapY = 116;
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        const int row = (int)i / 4, col = (int)i % 4;
        knobs[i]->setBounds(x0 + col * gapX, y0 + row * gapY, w, h);
        knobs[i]->setName(labels[i]);
    }
}
void ResonanzNoiseAudioProcessorEditor::timerCallback() { repaint(); }
