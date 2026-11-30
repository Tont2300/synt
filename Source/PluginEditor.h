#pragma once

#include "PluginProcessor.h"

class VoiceSynthEditor : public juce::GenericAudioProcessorEditor
{
public:
    explicit VoiceSynthEditor (VoiceSynthProcessor& p) : juce::GenericAudioProcessorEditor (p)
    {
        setSize (420, 560);
    }
};
