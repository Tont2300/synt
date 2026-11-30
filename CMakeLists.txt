cmake_minimum_required(VERSION 3.22)
project(VoiceSynth VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

option(VOICESYNTH_COPY_AFTER_BUILD "Copier le VST3 dans le dossier VST3 système après compilation" ON)

juce_add_plugin(VoiceSynth
    COMPANY_NAME "Home"
    PLUGIN_MANUFACTURER_CODE Hmst
    PLUGIN_CODE Vsyn
    FORMATS VST3
    PRODUCT_NAME "Voice Synth"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD ${VOICESYNTH_COPY_AFTER_BUILD})

target_sources(VoiceSynth PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.h
    Source/Dsp.h)

target_compile_definitions(VoiceSynth PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(VoiceSynth
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
