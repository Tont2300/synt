#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace ids
{
    constexpr auto wave     = "wave";
    constexpr auto octave   = "octave";
    constexpr auto glide    = "glide";
    constexpr auto snap     = "snap";
    constexpr auto sens     = "sens";
    constexpr auto gate     = "gate";
    constexpr auto attack   = "attack";
    constexpr auto release  = "release";
    constexpr auto detune   = "detune";
    constexpr auto sub      = "sub";
    constexpr auto cutoff   = "cutoff";
    constexpr auto dry      = "dry";
    constexpr auto output   = "output";
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout VoiceSynthProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ids::wave, 1 }, "Forme d'onde",
                                                         StringArray { "Sinus", "Dent de scie", "Carré", "Triangle" }, 1));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { ids::octave, 1 }, "Octave", -2, 2, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::glide, 1 }, "Glide (ms)",
                                                        NormalisableRange<float> (0.0f, 500.0f, 0.1f, 0.5f), 30.0f));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ids::snap, 1 }, "Quantifier (demi-tons)", false));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::sens, 1 }, "Sensibilité volume (dB)",
                                                        NormalisableRange<float> (-12.0f, 40.0f, 0.1f), 16.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::gate, 1 }, "Seuil gate (dB)",
                                                        NormalisableRange<float> (-80.0f, -10.0f, 0.1f), -48.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::attack, 1 }, "Attaque enveloppe (ms)",
                                                        NormalisableRange<float> (0.5f, 100.0f, 0.1f, 0.5f), 5.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::release, 1 }, "Relâchement enveloppe (ms)",
                                                        NormalisableRange<float> (5.0f, 1000.0f, 0.1f, 0.5f), 80.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::detune, 1 }, "Désaccord (cents)",
                                                        NormalisableRange<float> (0.0f, 50.0f, 0.1f), 8.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::sub, 1 }, "Sub-oscillateur",
                                                        NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.3f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::cutoff, 1 }, "Filtre (Hz)",
                                                        NormalisableRange<float> (200.0f, 18000.0f, 1.0f, 0.3f), 8000.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::dry, 1 }, "Voix directe",
                                                        NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::output, 1 }, "Sortie (dB)",
                                                        NormalisableRange<float> (-30.0f, 6.0f, 0.1f), -6.0f));

    return { p.begin(), p.end() };
}

//==============================================================================
VoiceSynthProcessor::VoiceSynthProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
}

bool VoiceSynthProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    const auto in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo()
           || in == juce::AudioChannelSet::disabled();
}

void VoiceSynthProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    fs = sampleRate;

    detector.prepare (fs);
    follower.prepare (fs);

    hpCoef = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * 80.0f / (float) fs);
    hpState = 0.0f;
    hopCounter = 0;
    unvoicedHops = 1000;
    gateOpen = false;
    voiced = false;
    gain = 0.0f;
    phase1 = phase2 = phaseSub = 0.0f;

    juce::dsp::ProcessSpec spec { fs, (juce::uint32) juce::jmax (1, samplesPerBlock), 1 };
    filter.prepare (spec);
    filter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    filter.reset();
}

//==============================================================================
void VoiceSynthProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int n      = buffer.getNumSamples();

    // --- paramètres
    const auto wave     = (Waveform) (int) *apvts.getRawParameterValue (ids::wave);
    const int octave    = (int) *apvts.getRawParameterValue (ids::octave);
    const float glideMs = *apvts.getRawParameterValue (ids::glide);
    const bool snap     = *apvts.getRawParameterValue (ids::snap) > 0.5f;
    const float sensG   = juce::Decibels::decibelsToGain ((float) *apvts.getRawParameterValue (ids::sens));
    const float gateDb  = *apvts.getRawParameterValue (ids::gate);
    const float openThr  = juce::Decibels::decibelsToGain (gateDb);
    const float closeThr = juce::Decibels::decibelsToGain (gateDb - 4.0f);
    const float detune  = *apvts.getRawParameterValue (ids::detune);
    const float subLvl  = *apvts.getRawParameterValue (ids::sub);
    const float cutoff  = *apvts.getRawParameterValue (ids::cutoff);
    const float dryG    = *apvts.getRawParameterValue (ids::dry);
    const float outG    = juce::Decibels::decibelsToGain ((float) *apvts.getRawParameterValue (ids::output));

    follower.setTimes (*apvts.getRawParameterValue (ids::attack),
                       *apvts.getRawParameterValue (ids::release));
    filter.setCutoffFrequency (juce::jlimit (20.0f, (float) (fs * 0.45), cutoff));

    const float glideCoef = glideMs <= 0.5f ? 1.0f
                                            : 1.0f - std::exp (-1.0f / (float) (fs * 0.001 * glideMs));
    const float gainCoef  = 1.0f - std::exp (-1.0f / (float) (fs * 0.005)); // lissage du volume ~5 ms
    const float detuneRatio = std::exp2 (detune / 1200.0f);
    const float octaveRatio = std::exp2 ((float) octave);

    float* chans[2] = { nullptr, nullptr };
    for (int ch = 0; ch < juce::jmin (2, buffer.getNumChannels()); ++ch)
        chans[ch] = buffer.getWritePointer (ch);

    for (int i = 0; i < n; ++i)
    {
        // --- entrée micro (mono)
        float in = 0.0f;
        for (int ch = 0; ch < juce::jmin (2, numIn); ++ch)
            in += chans[ch][i];
        if (numIn > 1) in *= 0.5f;

        // filtre passe-haut léger pour l'analyse (supprime le souffle / rumble)
        hpState += hpCoef * (in - hpState);
        const float analysis = in - hpState;

        // --- volume de la voix -> enveloppe
        const float env = follower.process (analysis);

        if (! gateOpen && env > openThr)  gateOpen = true;
        else if (gateOpen && env < closeThr) gateOpen = false;

        // --- hauteur de la voix
        detector.push (analysis);
        if (++hopCounter >= hopSize)
        {
            hopCounter = 0;

            if (gateOpen)
            {
                float conf = 0.0f;
                const float f = detector.detect (conf);

                if (f > 0.0f && conf > 0.7f)
                {
                    float note = 69.0f + 12.0f * std::log2 (f / 440.0f);
                    if (snap) note = std::round (note);

                    if (! voiced) currentNote = note; // pas de glide depuis une ancienne note
                    targetNote = note;
                    voiced = true;
                    unvoicedHops = 0;
                }
                else if (++unvoicedHops > voicedHoldHops)
                {
                    voiced = false;
                }
            }
            else
            {
                voiced = false;
            }
        }

        // --- glide (dans le domaine des notes = glissando musical)
        currentNote += (targetNote - currentNote) * glideCoef;
        const float freq = 440.0f * std::exp2 ((currentNote - 69.0f) / 12.0f) * octaveRatio;
        const float dt1  = juce::jlimit (1.0e-5f, 0.45f, freq / (float) fs);
        const float dt2  = juce::jlimit (1.0e-5f, 0.45f, dt1 * detuneRatio);
        const float dtS  = dt1 * 0.5f;

        // --- volume cible du synthé = volume de la voix
        const float targetGain = (gateOpen && voiced) ? juce::jlimit (0.0f, 1.0f, env * sensG) : 0.0f;
        gain += (targetGain - gain) * gainCoef;

        // --- synthé
        float s = 0.5f * (oscSample (wave, phase1, dt1) + oscSample (wave, phase2, dt2));
        s += subLvl * std::sin (juce::MathConstants<float>::twoPi * phaseSub);
        s /= (1.0f + subLvl);

        advancePhase (phase1, dt1);
        advancePhase (phase2, dt2);
        advancePhase (phaseSub, dtS);

        s = filter.processSample (0, s);

        const float out = s * gain * outG + in * dryG;

        for (int ch = 0; ch < numOut && ch < 2; ++ch)
            chans[ch][i] = out;
    }

    for (int ch = numOut; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, n);
}

//==============================================================================
juce::AudioProcessorEditor* VoiceSynthProcessor::createEditor()
{
    return new VoiceSynthEditor (*this);
}

void VoiceSynthProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void VoiceSynthProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VoiceSynthProcessor();
}
