cmake_minimum_required(VERSION 3.22)
project(Voicenator VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "")   # CI builds "arm64;x86_64"
endif()

option(VOICENATOR_COPY_PLUGIN "Copy the built plugins into the system plugin folders" ON)

# JUCE: a local copy in external/JUCE if there is one (fast, offline), otherwise fetched (CI).
if(EXISTS "${CMAKE_SOURCE_DIR}/external/JUCE/CMakeLists.txt")
    add_subdirectory(external/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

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
    VST3_CATEGORIES Fx
    COPY_PLUGIN_AFTER_BUILD ${VOICENATOR_COPY_PLUGIN})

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
