# chouchoufaderC — transparent automatic output fader.
cmake_minimum_required(VERSION 3.22)
project(chouchoufaderC VERSION 1.0.0)

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/chouchou.cmake")

juce_add_plugin(chouchoufaderC
    COMPANY_NAME "chouchou"
    BUNDLE_ID "com.chouchou.chouchoufaderC"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${CHOUCHOU_COPY_AFTER_BUILD}
    PLUGIN_MANUFACTURER_CODE ChoU
    PLUGIN_CODE cFdC
    FORMATS ${CHOUCHOU_PLUGIN_FORMATS}
    AAX_CATEGORY Effect
    PRODUCT_NAME "chouchoufaderC"
    DESCRIPTION "Transparent automatic output fader: gain only, no coloration"
    VST3_CATEGORIES Fx)

juce_generate_juce_header(chouchoufaderC)

set(CHOUCHOU_FADERC_SOURCES
    Source/FaderEngine.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_sources(chouchoufaderC PRIVATE ${CHOUCHOU_FADERC_SOURCES})

chouchou_plugin_defaults(chouchoufaderC)

target_link_libraries(chouchoufaderC
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(CHOUCHOU_BUILD_TESTS)
    juce_add_console_app(FaderSelfTest PRODUCT_NAME "FaderSelfTest")
    juce_generate_juce_header(FaderSelfTest)
    target_sources(FaderSelfTest PRIVATE Tools/FaderSelfTest/main.cpp ${CHOUCHOU_FADERC_SOURCES})
    target_include_directories(FaderSelfTest PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")
    target_compile_definitions(FaderSelfTest PRIVATE
        JucePlugin_Name="chouchoufaderC"
        JucePlugin_Manufacturer="chouchou"
        JucePlugin_PluginCode=0x63466443
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(FaderSelfTest PRIVATE
        juce::juce_audio_utils
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
