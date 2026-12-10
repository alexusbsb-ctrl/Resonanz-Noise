#pragma once
#include <juce_dsp/juce_dsp.h>
#include <vector>
#include <cmath>

// Adaptive spectral noise reducer (STFT, 2048 / hop 512, sqrt-Hann).
// The noise profile is learned continuously per frequency bin by minimum tracking,
// so it removes steady noise (hiss, hum, fans, room tone) even UNDER the signal,
// which a gate alone can never do. Latency = FFT size samples (reported to the host).
class SpectralDenoiser
{
public:
    static constexpr int order = 11, size = 1 << order, hop = size / 4, bins = size / 2 + 1;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        window.resize (size);
        for (int i = 0; i < size; ++i)
            window[(size_t) i] = std::sqrt (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) size));
        inBuf.assign (size, 0.f); outBuf.assign (size, 0.f); fftData.assign (size * 2, 0.f);
        power.assign (bins, 0.f); noise.assign (bins, 0.f); gain.assign (bins, 1.f);
        pos = 0; hopCount = 0; frames = 0;
        rise = std::pow (10.f, 0.3f * (float) hop / (float) sr);   // noise estimate may rise 3 dB/s
    }

    void setAmountDb (float db) { floorGain = std::pow (10.f, -db / 20.f); amountDb = db; }

    float process (float x) noexcept
    {
        inBuf[(size_t) pos] = x;
        const float y = outBuf[(size_t) pos];
        outBuf[(size_t) pos] = 0.f;
        pos = (pos + 1) % size;
        if (++hopCount >= hop) { hopCount = 0; processFrame(); }
        return y;
    }

private:
    void processFrame() noexcept
    {
        for (int i = 0; i < size; ++i)   // oldest sample first
            fftData[(size_t) i] = inBuf[(size_t) ((pos + i) % size)] * window[(size_t) i];
        std::fill (fftData.begin() + size, fftData.end(), 0.f);
        fft.performRealOnlyForwardTransform (fftData.data(), true);

        const bool bypass = amountDb < 0.1f;
        for (int b = 0; b < bins; ++b)
        {
            const float re = fftData[(size_t) (2 * b)], im = fftData[(size_t) (2 * b + 1)];
            const float p = re * re + im * im;
            float& P = power[(size_t) b]; float& Nn = noise[(size_t) b];
            P = frames == 0 ? p : 0.85f * P + 0.15f * p;
            if (frames == 0) Nn = P;
            else Nn = P < Nn ? 0.9f * Nn + 0.1f * P : Nn * rise;
            float g = 1.f;
            if (! bypass)
            {
                g = 1.f - 3.0f * Nn / (P + 1.0e-20f);              // over-subtraction compensates min-tracking bias
                g = std::sqrt (juce::jmax (0.f, g));
                g = juce::jmax (floorGain, g);
            }
            float& G = gain[(size_t) b];
            G = g > G ? 0.6f * G + 0.4f * g : 0.85f * G + 0.15f * g;   // fast open, smooth close (less "musical noise")
            if (! std::isfinite (G)) G = 1.f;
            fftData[(size_t) (2 * b)] = re * G; fftData[(size_t) (2 * b + 1)] = im * G;
        }
        if (frames < 1000000) ++frames;
        fft.performRealOnlyInverseTransform (fftData.data());
        for (int i = 0; i < size; ++i)   // overlap-add; sqrt-Hann^2 at 75% overlap sums to 2
            outBuf[(size_t) ((pos + i) % size)] += fftData[(size_t) i] * window[(size_t) i] * 0.5f;
    }

    juce::dsp::FFT fft { order };
    std::vector<float> window, inBuf, outBuf, fftData, power, noise, gain;
    int pos = 0, hopCount = 0, frames = 0;
    double sr = 44100.0;
    float rise = 1.f, floorGain = 0.1f, amountDb = 20.f;
};
