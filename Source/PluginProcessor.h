#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Dsp.h"

class VoiceSynthProcessor : public juce::AudioProcessor
{
public:
    VoiceSynthProcessor();
    ~VoiceSynthProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Voice Synth"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    static constexpr int hopSize = 512;       // détection de hauteur toutes les 512 samples
    static constexpr int voicedHoldHops = 4;  // tenue après perte de détection

    double fs = 44100.0;

    // analyse
    PitchDetector detector;
    EnvelopeFollower follower;
    float hpState = 0.0f, hpCoef = 0.0f;
    int hopCounter = 0;
    int unvoicedHops = 1000;
    bool gateOpen = false;
    bool voiced = false;

    // synthé
    float targetNote = 57.0f, currentNote = 57.0f;
    float phase1 = 0.0f, phase2 = 0.0f, phaseSub = 0.0f;
    float gain = 0.0f;
    juce::dsp::StateVariableTPTFilter<float> filter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoiceSynthProcessor)
};
