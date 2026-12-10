#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

ResonanzNoiseAudioProcessor::ResonanzNoiseAudioProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout ResonanzNoiseAudioProcessor::createLayout()
{
    using P = juce::AudioParameterFloat; using R = juce::NormalisableRange<float>;
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<P> (juce::ParameterID { "threshold", 1 }, "Threshold", R (-90.f, 0.f, 0.1f), -60.f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<P> (juce::ParameterID { "hysteresis", 1 }, "Hysteresis", R (0.f, 20.f, 0.1f), 6.f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<P> (juce::ParameterID { "range", 1 }, "Range", R (-100.f, 0.f, 0.1f), -80.f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<P> (juce::ParameterID { "mass", 1 }, "Mass", R (0.f, 1.f, 0.001f), 0.35f));
    l.add (std::make_unique<P> (juce::ParameterID { "tension", 1 }, "Tension", R (0.f, 1.f, 0.001f), 0.6f));
    l.add (std::make_unique<P> (juce::ParameterID { "damping", 1 }, "Damping", R (0.f, 1.f, 0.001f), 0.7f));
    l.add (std::make_unique<P> (juce::ParameterID { "hold", 1 }, "Hold", R (0.f, 500.f, 1.f, 0.5f), 40.f, juce::AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<P> (juce::ParameterID { "sidechainHP", 1 }, "Sidechain HP", R (20.f, 2000.f, 1.f, 0.3f), 80.f, juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (std::make_unique<P> (juce::ParameterID { "ceiling", 1 }, "Ceiling", R (-12.f, 0.f, 0.1f), -0.3f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<P> (juce::ParameterID { "output", 1 }, "Output", R (-24.f, 12.f, 0.1f), 0.f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "softclip", 1 }, "Soft Clip", true));
    l.add (std::make_unique<P> (juce::ParameterID { "denoise", 1 }, "Denoise", R (0.f, 40.f, 0.1f), 18.f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "autothr", 1 }, "Auto Threshold", true));
    return l;
}

void ResonanzNoiseAudioProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate; valve.reset(); env = 0.f; isOpen = false; holdCounter = 0; limGain = 1.f;
    std::fill (std::begin (hpState), std::end (hpState), 0.f);
    std::fill (std::begin (hpPrevX), std::end (hpPrevX), 0.f);
    for (auto& d : denoisers) d.prepare (sampleRate);
    floorDb = -40.f;
    setLatencySamples (SpectralDenoiser::size);
}

bool ResonanzNoiseAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && o == l.getMainInputChannelSet();
}

static inline float sanitize (float x) noexcept
{
    if (! std::isfinite (x)) return 0.0f;           // NaN / Inf protection
    if (std::abs (x) < 1.0e-15f) return 0.0f;       // denormal flush
    return x;
}

void ResonanzNoiseAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int nCh = juce::jmin (getTotalNumInputChannels(), 2), n = buffer.getNumSamples();
    for (int c = nCh; c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, n);

    auto p = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    const float userThrDb = p ("threshold"), hysDb = p ("hysteresis");
    const bool autoThr = p ("autothr") > 0.5f;
    const float denoiseDb = p ("denoise");
    for (auto& dn : denoisers) dn.setAmountDb (denoiseDb);
    const float floorFall = std::exp (-1.f / (0.05f * (float) sr)), floorRise = 6.0f / (float) sr; // dB per sample
    float thrDb = userThrDb;
    const float floorG = juce::Decibels::decibelsToGain (p ("range"), -100.f);
    const float mass = 0.0005f + p ("mass") * 0.02f;
    const float k = (50.f + p ("tension") * 4000.f) / mass * 0.001f;   // spring constant / mass
    const float d = (2.f + p ("damping") * 120.f);                     // damping / mass
    const int holdSamples = (int) (p ("hold") * 0.001 * sr);
    const float hpA = std::exp (-juce::MathConstants<float>::twoPi * p ("sidechainHP") / (float) sr);
    const float ceiling = juce::Decibels::decibelsToGain (p ("ceiling"));
    const float outG = juce::Decibels::decibelsToGain (p ("output"));
    const bool soft = p ("softclip") > 0.5f;
    const float dt = 1.0f / (float) sr;
    const float envAtt = std::exp (-1.f / (0.002f * (float) sr)), envRel = std::exp (-1.f / (0.05f * (float) sr));
    const float limRel = std::exp (-1.f / (0.08f * (float) sr));

    float peakIn = 0.f, peakOut = 0.f, minLim = 1.f;
    for (int i = 0; i < n; ++i)
    {
        float det = 0.f;
        for (int c = 0; c < nCh; ++c)
        {
            float x = sanitize (denoisers[c].process (sanitize (buffer.getSample (c, i))));
            buffer.setSample (c, i, x);
            peakIn = juce::jmax (peakIn, std::abs (x));
            float hp = hpA * (hpState[c] + x - hpPrevX[c]);   // one-pole HP sidechain
            hpPrevX[c] = x; hpState[c] = sanitize (hp);
            det = juce::jmax (det, hp * hp);   // power detector (RMS) - ignores isolated noise peaks
        }
        env = det > env ? envAtt * env + (1 - envAtt) * det : envRel * env + (1 - envRel) * det;
        env = sanitize (env);
        const float envDb = 10.f * std::log10 (env + 1.0e-12f);

        // Adaptive noise floor: falls fast to quiet parts, rises slowly (6 dB/s)
        floorDb = envDb < floorDb ? floorFall * floorDb + (1 - floorFall) * envDb : floorDb + floorRise;
        thrDb = autoThr ? juce::jlimit (-90.f, -20.f, juce::jmax (userThrDb, floorDb + hysDb + 6.f)) : userThrDb;
        const float openThr = juce::Decibels::decibelsToGain (thrDb);
        const float closeThr = juce::Decibels::decibelsToGain (thrDb - hysDb);
        const float envLin = std::sqrt (env);

        if (envLin > openThr) { isOpen = true; holdCounter = holdSamples; }
        else if (envLin < closeThr) { if (holdCounter > 0) --holdCounter; else isOpen = false; }

        const float pos = valve.process (isOpen ? 1.f : 0.f, k * 1000.f, d * 10.f, dt);
        const float shaped = pos * pos * (3.f - 2.f * pos);      // smooth valve aperture
        const float g = floorG + (1.f - floorG) * shaped;

        // Safety limiter: instant attack peak detector, smooth release
        float peak = 0.f;
        for (int c = 0; c < nCh; ++c) peak = juce::jmax (peak, std::abs (buffer.getSample (c, i) * g * outG));
        const float need = peak > ceiling ? ceiling / peak : 1.f;
        limGain = need < limGain ? need : limRel * limGain + (1 - limRel) * need;
        minLim = juce::jmin (minLim, limGain);

        for (int c = 0; c < nCh; ++c)
        {
            float y = buffer.getSample (c, i) * g * outG * limGain;
            if (soft) y = ceiling * std::tanh (y / ceiling);         // soft clipper
            y = juce::jlimit (-ceiling, ceiling, y);                  // hard safety clip
            y = sanitize (y);                                         // final NaN/denormal guard
            buffer.setSample (c, i, y);
            peakOut = juce::jmax (peakOut, std::abs (y));
        }
        meterGate.store (shaped);
    }
    meterThr.store (thrDb);
    meterEnv.store (10.f * std::log10 (env + 1.0e-12f));
    meterIn.store (juce::Decibels::gainToDecibels (peakIn, -100.f));
    meterOut.store (juce::Decibels::gainToDecibels (peakOut, -100.f));
    meterLimit.store (juce::Decibels::gainToDecibels (minLim, -100.f));
}

void ResonanzNoiseAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}
void ResonanzNoiseAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}
juce::AudioProcessorEditor* ResonanzNoiseAudioProcessor::createEditor() { return new ResonanzNoiseAudioProcessorEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ResonanzNoiseAudioProcessor(); }
