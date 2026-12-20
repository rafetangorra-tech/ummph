cmake_minimum_required(VERSION 3.22)

# Universal binary (Apple silicon + Intel). Must be set before project().
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build architectures" FORCE)
# Xcode 27.3 supports deployment targets from 12.0 up.
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version")

project(Ummph VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# JUCE 8, cloned into the project folder (spec: Format and toolchain).
add_subdirectory(JUCE)

# Plugin identity. Keep every value below fixed once released,
# or saved Logic projects lose the plugin.
juce_add_plugin(Ummph
    PRODUCT_NAME "Ummph"
    COMPANY_NAME "Joe2Pro"
    BUNDLE_ID com.joe2pro.ummph
    PLUGIN_MANUFACTURER_CODE J2Pr
    PLUGIN_CODE Ummp
    FORMATS AU VST3 Standalone
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Dynamics
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE)

# The five build images (spec: Image assets).
juce_add_binary_data(UmmphAssets
    NAMESPACE UmmphAssets
    SOURCES
        "Resources/ummph-faceplate-pads@2x.png"
        Resources/ummph-faceplate-pads.png
        Resources/ummph-knob.png
        Resources/ummph-switch-on.png
        Resources/ummph-switch-off.png)

target_sources(Ummph PRIVATE
    Source/Parameters.cpp
    Source/UmmphEngine.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(Ummph PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Ummph
    PRIVATE
        UmmphAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Offline checks (state round trip, null test, clamp, sample rates, block sizes).
# Run with: build/UmmphTests_artefacts/Release/UmmphTests
juce_add_console_app(UmmphTests PRODUCT_NAME "UmmphTests")

target_sources(UmmphTests PRIVATE
    Tests/Tests.cpp
    Source/Parameters.cpp
    Source/UmmphEngine.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(UmmphTests PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

target_link_libraries(UmmphTests
    PRIVATE
        UmmphAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
