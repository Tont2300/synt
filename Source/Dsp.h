#pragma once

#include <juce_core/juce_core.h>
#include <cmath>
#include <vector>

//==============================================================================
// Détecteur de hauteur (algorithme YIN) : renvoie la fréquence fondamentale
// de la voix, ou 0 si le signal n'est pas "voisé" (bruit, consonnes, silence).
class PitchDetector
{
public:
    static constexpr int windowSize = 2048;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        ring.assign ((size_t) windowSize, 0.0f);
        linear.assign ((size_t) windowSize, 0.0f);
        d.assign ((size_t) windowSize / 2 + 2, 0.0f);
        writePos = 0;
    }

    void push (float x) noexcept
    {
        ring[(size_t) writePos] = x;
        writePos = (writePos + 1) % windowSize;
    }

    // Renvoie la fréquence en Hz (0 = pas de hauteur détectée).
    float detect (float& confidence) noexcept
    {
        confidence = 0.0f;

        for (int i = 0; i < windowSize; ++i)
            linear[(size_t) i] = ring[(size_t) ((writePos + i) % windowSize)];

        const int W      = windowSize / 2;
        const int tauMin = juce::jmax (2, (int) (fs / 1000.0)); // 1000 Hz max
        const int tauMax = juce::jmin (W - 1, (int) (fs / 70.0)); // 70 Hz min

        // 1) fonction de différence
        d[0] = 0.0f;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            float sum = 0.0f;
            for (int j = 0; j < W; ++j)
            {
                const float diff = linear[(size_t) j] - linear[(size_t) (j + tau)];
                sum += diff * diff;
            }
            d[(size_t) tau] = sum;
        }

        // 2) différence cumulative normalisée
        float running = 0.0f;
        d[0] = 1.0f;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            running += d[(size_t) tau];
            d[(size_t) tau] = running > 1.0e-9f ? d[(size_t) tau] * (float) tau / running : 1.0f;
        }

        // 3) premier minimum sous le seuil
        int best = -1;
        for (int tau = tauMin; tau <= tauMax; ++tau)
        {
            if (d[(size_t) tau] < threshold)
            {
                while (tau + 1 <= tauMax && d[(size_t) tau + 1] < d[(size_t) tau])
                    ++tau;
                best = tau;
                break;
            }
        }

        if (best < 0)
            return 0.0f;

        // 4) interpolation parabolique
        float tauEst = (float) best;
        if (best > 1 && best < tauMax)
        {
            const float s0 = d[(size_t) best - 1];
            const float s1 = d[(size_t) best];
            const float s2 = d[(size_t) best + 1];
            const float denom = 2.0f * (2.0f * s1 - s2 - s0);
            if (std::abs (denom) > 1.0e-9f)
                tauEst += (s2 - s0) / denom;
        }

        confidence = 1.0f - d[(size_t) best];
        return (float) (fs / (double) tauEst);
    }

private:
    double fs = 44100.0;
    float threshold = 0.15f;
    int writePos = 0;
    std::vector<float> ring, linear, d;
};

//==============================================================================
// Suiveur d'enveloppe (attaque / relâchement)
class EnvelopeFollower
{
public:
    void prepare (double sampleRate) noexcept { fs = sampleRate; env = 0.0f; }

    void setTimes (float attackMs, float releaseMs) noexcept
    {
        attackCoef  = std::exp (-1.0f / (float) (fs * 0.001 * juce::jmax (0.1f, attackMs)));
        releaseCoef = std::exp (-1.0f / (float) (fs * 0.001 * juce::jmax (0.1f, releaseMs)));
    }

    float process (float x) noexcept
    {
        const float r = std::abs (x);
        const float c = r > env ? attackCoef : releaseCoef;
        env = c * env + (1.0f - c) * r;
        return env;
    }

private:
    double fs = 44100.0;
    float env = 0.0f, attackCoef = 0.0f, releaseCoef = 0.0f;
};

//==============================================================================
// Oscillateur anti-aliasé (PolyBLEP)
enum class Waveform { sine = 0, saw, square, triangle };

inline float polyBlep (float t, float dt) noexcept
{
    if (t < dt)         { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt)  { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

inline float oscSample (Waveform w, float phase, float dt) noexcept
{
    constexpr float twoPi = 6.283185307179586f;
    switch (w)
    {
        case Waveform::sine:     return std::sin (twoPi * phase);
        case Waveform::saw:      return 2.0f * phase - 1.0f - polyBlep (phase, dt);
        case Waveform::square:
        {
            float p2 = phase + 0.5f;
            if (p2 >= 1.0f) p2 -= 1.0f;
            return (phase < 0.5f ? 1.0f : -1.0f) + polyBlep (phase, dt) - polyBlep (p2, dt);
        }
        case Waveform::triangle: return 1.0f - 4.0f * std::abs (phase - 0.5f);
    }
    return 0.0f;
}

inline void advancePhase (float& phase, float dt) noexcept
{
    phase += dt;
    if (phase >= 1.0f) phase -= 1.0f;
}
