cmake_minimum_required(VERSION 3.15)

project(MAKEIT VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_subdirectory(third_party/JUCE)

juce_add_binary_data(MAKEIT_Assets
    HEADER_NAME "MakeitAssets.h"
    NAMESPACE MakeitAssets
    SOURCES
        Assets/nouita_wordmark.png
        Assets/nouita_icon.png
)

juce_add_plugin(MAKEIT
    COMPANY_NAME "Nouita"
    BUNDLE_ID "com.nouita.makeit"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Nuit
    PLUGIN_CODE Mkt1
    FORMATS VST3 Standalone
    PRODUCT_NAME "MAKEIT"
    VST3_CATEGORIES Fx Dynamics EQ
)

target_sources(MAKEIT
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/Parameters.h
        Source/Dsp/MakeitEngine.cpp
        Source/Dsp/MakeitEngine.h
)

target_compile_definitions(MAKEIT
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0
)

target_link_libraries(MAKEIT
    PRIVATE
        MAKEIT_Assets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# Standalone DSP verification test executable
juce_add_console_app(MAKEIT_Tests
    PRODUCT_NAME "MAKEIT_Tests"
)

target_sources(MAKEIT_Tests
    PRIVATE
        Tests/DspVerification.cpp
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/Parameters.h
        Source/Dsp/MakeitEngine.cpp
        Source/Dsp/MakeitEngine.h
)

target_compile_definitions(MAKEIT_Tests
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0
        JUCE_STANDALONE_APPLICATION=0
)

target_link_libraries(MAKEIT_Tests
    PRIVATE
        MAKEIT_Assets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
