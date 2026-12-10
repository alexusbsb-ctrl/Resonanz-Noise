#include "PluginEditor.h"

static const juce::Colour bg (0xff0b0d12), panel (0xff141823), cyan (0xff22e4ff), magenta (0xffff3db8), text (0xffd8e1f0);

void NeonLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (8);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) / 2, cx = b.getCentreX(), cy = b.getCentreY();
    const float ang = a0 + pos * (a1 - a0);
    juce::Path track; track.addCentredArc (cx, cy, r, r, 0, a0, a1, true);
    g.setColour (juce::Colour (0xff232a3a)); g.strokePath (track, juce::PathStrokeType (4, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path val; val.addCentredArc (cx, cy, r, r, 0, a0, ang, true);
    g.setGradientFill (juce::ColourGradient (cyan, cx - r, cy, magenta, cx + r, cy, false));
    g.strokePath (val, juce::PathStrokeType (4, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (panel.brighter (0.15f)); g.fillEllipse (cx - r * 0.72f, cy - r * 0.72f, r * 1.44f, r * 1.44f);
    juce::Path dot; dot.addEllipse (-3, -r * 0.62f, 6, 6);
    g.setColour (cyan); g.fillPath (dot, juce::AffineTransform::rotation (ang).translated (cx, cy));
}

ResonanzNoiseAudioProcessorEditor::ResonanzNoiseAudioProcessorEditor (ResonanzNoiseAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    const char* ids[] = { "denoise", "threshold", "hysteresis", "range", "hold", "sidechainHP", "mass", "tension", "damping", "ceiling", "output" };
    const char* names[] = { "DENOISE", "THRESHOLD", "HYSTERESIS", "RANGE", "HOLD", "SC HP", "MASS", "TENSION", "DAMPING", "CEILING", "OUTPUT" };
    for (int i = 0; i < 11; ++i)
    {
        auto& k = knobs[(size_t) i];
        k.s.setLookAndFeel (&look);
        k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
        k.s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        k.s.setColour (juce::Slider::textBoxTextColourId, text);
        k.l.setText (names[i], juce::dontSendNotification);
        k.l.setJustificationType (juce::Justification::centred);
        k.l.setColour (juce::Label::textColourId, text.withAlpha (0.7f));
        k.l.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        addAndMakeVisible (k.s); addAndMakeVisible (k.l);
        k.a = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, ids[i], k.s);
    }
    softClip.setColour (juce::ToggleButton::textColourId, text);
    softClip.setColour (juce::ToggleButton::tickColourId, cyan);
    addAndMakeVisible (softClip);
    softAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "softclip", softClip);
    autoThr.setColour (juce::ToggleButton::textColourId, text);
    autoThr.setColour (juce::ToggleButton::tickColourId, cyan);
    addAndMakeVisible (autoThr);
    autoAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "autothr", autoThr);
    setResizable (true, true);
    setResizeLimits (760, 480, 1400, 900);
    setSize (860, 520);
    startTimerHz (30);
}

ResonanzNoiseAudioProcessorEditor::~ResonanzNoiseAudioProcessorEditor()
{
    for (auto& k : knobs) k.s.setLookAndFeel (nullptr);
}

void ResonanzNoiseAudioProcessorEditor::timerCallback()
{
    inDb = juce::jmax (proc.meterIn.load(), inDb - 1.5f);
    outDb = juce::jmax (proc.meterOut.load(), outDb - 1.5f);
    gate = proc.meterGate.load(); lim = proc.meterLimit.load();
    thrDb = proc.meterThr.load(); envDb = proc.meterEnv.load();
    history[(size_t) histPos] = gate; histPos = (histPos + 1) % (int) history.size();
    repaint();
}

void ResonanzNoiseAudioProcessorEditor::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (bg, 0, 0, juce::Colour (0xff10152a), 0, b.getHeight(), false));
    g.fillAll();
    g.setColour (cyan); g.setFont (juce::FontOptions (28.0f, juce::Font::bold));
    g.drawText ("RESONANZ", 24, 16, 200, 34, juce::Justification::left);
    g.setColour (magenta); g.drawText ("NOISE", 178, 16, 140, 34, juce::Justification::left);
    g.setColour (text.withAlpha (0.5f)); g.setFont (juce::FontOptions (12.0f));
    g.drawText ("SPECTRAL DENOISER + PHYSICAL MODELING GATE", 24, 48, 400, 16, juce::Justification::left);

    // Valve scope
    auto scope = juce::Rectangle<float> (24, 76, b.getWidth() - 140, 120);
    g.setColour (panel); g.fillRoundedRectangle (scope, 10);
    juce::Path pth;
    for (size_t i = 0; i < history.size(); ++i)
    {
        const float v = history[(i + (size_t) histPos) % history.size()];
        const float x = scope.getX() + scope.getWidth() * (float) i / (float) (history.size() - 1);
        const float y = scope.getBottom() - 10 - v * (scope.getHeight() - 20);
        if (i == 0) pth.startNewSubPath (x, y); else pth.lineTo (x, y);
    }
    g.setGradientFill (juce::ColourGradient (cyan, scope.getX(), 0, magenta, scope.getRight(), 0, false));
    g.strokePath (pth, juce::PathStrokeType (2.5f));
    g.setColour (text.withAlpha (0.5f));
    g.drawText ("VALVE " + juce::String (juce::roundToInt (gate * 100)) + "%", scope.reduced (10).toNearestInt(), juce::Justification::topRight);
    g.drawText ("LEVEL " + juce::String (envDb, 1) + " dB   THR " + juce::String (thrDb, 1) + " dB", scope.reduced (10).toNearestInt(), juce::Justification::topLeft);

    // Meters
    auto meter = [&] (float x, float db, juce::Colour c, const char* label)
    {
        auto r = juce::Rectangle<float> (x, 76, 22, 120);
        g.setColour (panel); g.fillRoundedRectangle (r, 5);
        const float f = juce::jlimit (0.f, 1.f, (db + 60.f) / 60.f);
        g.setColour (c); g.fillRoundedRectangle (r.withTop (r.getBottom() - r.getHeight() * f), 5);
        g.setColour (text.withAlpha (0.6f)); g.setFont (juce::FontOptions (10.0f));
        g.drawText (label, (int) x - 8, 198, 38, 14, juce::Justification::centred);
    };
    meter (b.getWidth() - 104, inDb, cyan, "IN");
    meter (b.getWidth() - 72, outDb, magenta, "OUT");
    g.setColour (lim < -0.1f ? magenta : text.withAlpha (0.4f));
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (lim < -0.1f ? "LIMIT " + juce::String (lim, 1) + " dB" : "SAFE", getWidth() - 130, 46, 110, 16, juce::Justification::right);

    g.setColour (panel.withAlpha (0.8f));
    g.fillRoundedRectangle (24, 222, b.getWidth() - 48, b.getHeight() - 246, 12);
}

void ResonanzNoiseAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (34).withTop (232);
    { auto bottom = area.removeFromBottom (24);
      softClip.setBounds (bottom.removeFromRight (110));
      autoThr.setBounds (bottom.removeFromRight (160)); }
    const int rowH = area.getHeight() / 2;
    for (int row = 0; row < 2; ++row)
    {
        auto r = area.removeFromTop (rowH);
        const int w = r.getWidth() / 6;
        for (int c = 0; c < 6; ++c)
        {
            auto cell = r.removeFromLeft (w);
            const int idx = row * 6 + c;
            if (idx >= (int) knobs.size()) break;
            auto& k = knobs[(size_t) idx];
            k.l.setBounds (cell.removeFromTop (16));
            k.s.setBounds (cell);
        }
    }
}
