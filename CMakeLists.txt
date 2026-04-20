cmake_minimum_required(VERSION 3.22)
project(OctoDrums VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Use local JUCE if available (dev), otherwise fetch from GitHub (CI)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../JUCE/CMakeLists.txt")
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../JUCE JUCE_build)
else()
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.12
    )
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(OctoDrums
    COMPANY_NAME "Octopus Audio"
    BUNDLE_ID "com.octopusaudio.octodrums"
    PLUGIN_MANUFACTURER_CODE Octp
    PLUGIN_CODE OcDr
    FORMATS VST3 Standalone
    PRODUCT_NAME "OctoDrums"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES "Instrument" "Drum"
)

target_sources(OctoDrums PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/DrumKit.cpp
    Source/PatternGenerator.cpp
)

target_compile_definitions(OctoDrums PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(OctoDrums PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_audio_plugin_client
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)
