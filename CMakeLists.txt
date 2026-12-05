cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")

project(SubForge VERSION 1.0.0)

add_subdirectory(deps/JUCE)

juce_add_plugin(SubForge
    COMPANY_NAME "SubForge"
    BUNDLE_ID com.subforge.subforge
    PLUGIN_MANUFACTURER_CODE Sfrg
    PLUGIN_CODE Sfg1
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "SubForge"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Dynamics EQ
    COPY_PLUGIN_AFTER_BUILD TRUE)

target_compile_features(SubForge PRIVATE cxx_std_17)

target_sources(SubForge PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(SubForge PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(SubForge
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

option(SUBFORGE_TESTS "Build DSP test" OFF)
if(SUBFORGE_TESTS)
    juce_add_console_app(SubForgeTest PRODUCT_NAME "SubForgeTest")
    target_sources(SubForgeTest PRIVATE Tests/DspTest.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_definitions(SubForgeTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="SubForge")
    target_link_libraries(SubForgeTest PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
