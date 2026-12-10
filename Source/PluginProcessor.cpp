#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
float safeSample(float x) noexcept
{
    if (! std::isfinite(x) || std::fpclassify(x) == FP_SUBNORMAL) return 0.0f;
    return x;
}
float dbToGain(float db) noexcept { return juce::Decibels::decibelsToGain(db); }
}

juce::AudioProcessorValueTreeState::ParameterLayout ResonanzNoiseAudioProcessor::createParameters()
{
    using APF = juce::AudioParameterFloat;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.push_back(std::make_unique<APF>("threshold", "Threshold", juce::NormalisableRange<float>(-80.0f, 0.0f, 0.1f), -42.0f));
    p.push_back(std::make_unique<APF>("attack", "Attack", juce::NormalisableRange<float>(0.1f, 100.0f, 0.1f, 0.5f), 5.0f));
    p.push_back(std::make_unique<APF>("release", "Release", juce::NormalisableRange<float>(10.0f, 1000.0f, 1.0f, 0.5f), 180.0f));
    p.push_back(std::make_unique<APF>("hold", "Hold", juce::NormalisableRange<float>(0.0f, 500.0f, 1.0f), 60.0f));
    p.push_back(std::make_unique<APF>("range", "Range", juce::NormalisableRange<float>(-80.0f, 0.0f, 0.1f), -48.0f));
    p.push_back(std::make_unique<APF>("knee", "Soft Knee", juce::NormalisableRange<float>(0.0f, 18.0f, 0.1f), 6.0f));
    p.push_back(std::make_unique<APF>("adapt", "Noise Adapt", juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 35.0f));
    p.push_back(std::make_unique<APF>("ceiling", "Safety Ceiling", juce::NormalisableRange<float>(-12.0f, 0.0f, 0.1f), -1.0f));
    return { p.begin(), p.end() };
}

ResonanzNoiseAudioProcessor::ResonanzNoiseAudioProcessor()
 : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                  .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
   parameters(*this, nullptr, "PARAMETERS", createParameters()) {}

bool ResonanzNoiseAudioProcessor::isBusesLayoutSupported(const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void ResonanzNoiseAudioProcessor::prepareToPlay(double sampleRate, int)
{
    sr = juce::jmax(1.0, sampleRate);
    envelope = 0.0f; noiseFloor = 0.0005f; gateGain = 1.0f; limiterEnvelope = 0.0f; holdCounter = 0.0f;
    juce::ScopedNoDenormals noDenormals;
}

void ResonanzNoiseAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    // Hosts may expose buffers with a different channel count during bus negotiation.
    // Never access more channels than the active main output bus.
    const int channels = juce::jmin(buffer.getNumChannels(), getTotalNumOutputChannels());
    const int samples = buffer.getNumSamples();
    if (channels <= 0 || samples <= 0)
        return;
    const float threshold = dbToGain(parameters.getRawParameterValue("threshold")->load());
    const float attackMs = parameters.getRawParameterValue("attack")->load();
    const float releaseMs = parameters.getRawParameterValue("release")->load();
    const float holdMs = parameters.getRawParameterValue("hold")->load();
    const float rangeGain = dbToGain(parameters.getRawParameterValue("range")->load());
    const float kneeDb = parameters.getRawParameterValue("knee")->load();
    const float adapt = parameters.getRawParameterValue("adapt")->load() / 100.0f;
    const float ceiling = dbToGain(parameters.getRawParameterValue("ceiling")->load());
    const float attackCoeff = std::exp(-1.0f / (float)(sr * attackMs * 0.001));
    const float releaseCoeff = std::exp(-1.0f / (float)(sr * releaseMs * 0.001));
    const float holdSamples = holdMs * 0.001f * (float)sr;
    float peakIn = 0.0f, peakOut = 0.0f, minGain = 1.0f;
    std::array<float*, 2> channelData { nullptr, nullptr };
    for (int ch = 0; ch < channels && ch < 2; ++ch)
        channelData[(size_t) ch] = buffer.getWritePointer(ch);

    for (int i = 0; i < samples; ++i)
    {
        float detector = 0.0f;
        for (int ch = 0; ch < channels && ch < 2; ++ch)
            detector = juce::jmax(detector, std::abs(safeSample(channelData[(size_t) ch][i])));
        peakIn = juce::jmax(peakIn, detector);
        const float envCoeff = detector > envelope ? attackCoeff : releaseCoeff;
        envelope = envCoeff * envelope + (1.0f - envCoeff) * detector;
        envelope = safeSample(envelope);

        // Adaptive noise-floor estimate follows quiet passages slowly and freezes on transients.
        if (envelope < noiseFloor * 2.5f)
            noiseFloor = (1.0f - 0.00002f - adapt * 0.00025f) * noiseFloor + (0.00002f + adapt * 0.00025f) * envelope;
        noiseFloor = juce::jlimit(0.000001f, 0.2f, safeSample(noiseFloor));
        const float adaptiveThreshold = juce::jmax(threshold, noiseFloor * (1.25f + adapt * 2.5f));
        const float levelDb = juce::Decibels::gainToDecibels(juce::jmax(envelope, 1.0e-8f));
        const float thresholdDb = juce::Decibels::gainToDecibels(juce::jmax(adaptiveThreshold, 1.0e-8f));
        const float knee = kneeDb;
        float target = 1.0f;
        if (levelDb < thresholdDb - knee * 0.5f) target = rangeGain;
        else if (knee > 0.001f && levelDb < thresholdDb + knee * 0.5f)
        {
            const float t = (levelDb - (thresholdDb - knee * 0.5f)) / knee;
            target = rangeGain + (1.0f - rangeGain) * (t * t * (3.0f - 2.0f * t));
        }
        if (target > gateGain) holdCounter = holdSamples;
        else if (holdCounter > 0.0f) { holdCounter -= 1.0f; target = juce::jmax(target, gateGain); }
        const float gateCoeff = target > gateGain ? attackCoeff : releaseCoeff;
        gateGain = gateCoeff * gateGain + (1.0f - gateCoeff) * target;
        gateGain = juce::jlimit(rangeGain, 1.0f, safeSample(gateGain));
        minGain = juce::jmin(minGain, gateGain);

        // Linked peak safety limiter with instantaneous attack and smooth release.
        const float limiterRelease = std::exp(-1.0f / (float)(sr * 0.08));
        for (int ch = 0; ch < channels && ch < 2; ++ch)
        {
            float x = safeSample(channelData[(size_t) ch][i]) * gateGain;
            const float absX = std::abs(x);
            if (absX > limiterEnvelope) limiterEnvelope = absX;
            else limiterEnvelope = limiterRelease * limiterEnvelope + (1.0f - limiterRelease) * absX;
            const float limiterGain = limiterEnvelope > ceiling ? ceiling / juce::jmax(limiterEnvelope, 1.0e-9f) : 1.0f;
            x *= limiterGain;
            // Soft clip is a final fault barrier; normal operation remains below the ceiling.
            x = ceiling * std::tanh(x / juce::jmax(ceiling, 1.0e-6f));
            x = safeSample(x);
            channelData[(size_t) ch][i] = x;
            peakOut = juce::jmax(peakOut, std::abs(x));
        }
    }
    inputLevel.store(peakIn); outputLevel.store(peakOut);
    reductionDb.store(juce::jlimit(0.0f, 80.0f, -juce::Decibels::gainToDecibels(juce::jmax(minGain, 1.0e-4f))));
}

juce::AudioProcessorEditor* ResonanzNoiseAudioProcessor::createEditor() { return new ResonanzNoiseAudioProcessorEditor(*this); }
void ResonanzNoiseAudioProcessor::getStateInformation(juce::MemoryBlock& d)
{
    const auto state = parameters.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, d);
}
void ResonanzNoiseAudioProcessor::setStateInformation(const void* data, int size)
{
    if (data == nullptr || size <= 0)
        return;
    if (auto xml = std::unique_ptr<juce::XmlElement>(getXmlFromBinary(data, size)))
        if (xml->hasTagName(parameters.state.getType()))
            parameters.replaceState(juce::ValueTree::fromXml(*xml));
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ResonanzNoiseAudioProcessor(); }
