cmake_minimum_required(VERSION 3.22)
project(Voicenator VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_OSX_ARCHITECTURES "arm64")
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0")

add_subdirectory(external/JUCE)

set(VOICENATOR_SOURCES src/PluginProcessor.cpp src/PluginEditor.cpp src/Creature.cpp src/Voice.cpp)

juce_add_plugin(Voicenator
    COMPANY_NAME "Pavel Konrad"
    BUNDLE_ID "dev.konrad.voicenator"
    PLUGIN_MANUFACTURER_CODE Pkon
    PLUGIN_CODE Vcnt
    FORMATS AU VST3
    PRODUCT_NAME "Voicenator"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD TRUE)

target_sources(Voicenator PRIVATE ${VOICENATOR_SOURCES})
target_compile_definitions(Voicenator PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Voicenator
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Plays a WAV file through the plugin, saves what it plays and a picture of the editor, without a host.
juce_add_console_app(voicenator_snapshot PRODUCT_NAME "voicenator_snapshot")
target_sources(voicenator_snapshot PRIVATE test/snapshot.cpp ${VOICENATOR_SOURCES})
target_include_directories(voicenator_snapshot PRIVATE src)
target_compile_definitions(voicenator_snapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
target_link_libraries(voicenator_snapshot
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
