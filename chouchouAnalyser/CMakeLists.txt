# chouchouAnalyser: compares the original (sidechain = A) with the processed signal (main input = B).
cmake_minimum_required(VERSION 3.22)
project(chouchouAnalyser VERSION 1.0.0)

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/chouchou.cmake")

juce_add_plugin(chouchouAnalyser
    COMPANY_NAME "chouchou"
    BUNDLE_ID "com.chouchou.chouchouAnalyser"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${CHOUCHOU_COPY_AFTER_BUILD}
    PLUGIN_MANUFACTURER_CODE ChoU
    PLUGIN_CODE cAna
    FORMATS ${CHOUCHOU_PLUGIN_FORMATS}
    AAX_CATEGORY Effect
    PRODUCT_NAME "chouchouAnalyser"
    DESCRIPTION "A/B analyser: waveform, spectrum, transfer function and measurements of original (sidechain) vs processed"
    VST3_CATEGORIES Fx Analyzer)

juce_generate_juce_header(chouchouAnalyser)

set(CHOUCHOU_ANALYSER_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/AnalysisCore.cpp
    Source/Views.cpp
    Source/WaveView.cpp
    Source/SpectrumView.cpp
    Source/Tools.cpp
    Source/Export.cpp)

target_sources(chouchouAnalyser PRIVATE ${CHOUCHOU_ANALYSER_SOURCES})

chouchou_plugin_defaults(chouchouAnalyser)

target_link_libraries(chouchouAnalyser
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(CHOUCHOU_BUILD_TESTS)
    set(CHOUCHOU_ANALYSER_TEST_DEFS
        JucePlugin_Name="chouchouAnalyser"
        JucePlugin_Manufacturer="chouchou"
        JucePlugin_PluginCode=0x63416e61
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)

    juce_add_console_app(AnalyserSelfTest PRODUCT_NAME "AnalyserSelfTest")
    juce_generate_juce_header(AnalyserSelfTest)
    target_sources(AnalyserSelfTest PRIVATE Tools/AnalyserSelfTest/main.cpp ${CHOUCHOU_ANALYSER_SOURCES})
    target_include_directories(AnalyserSelfTest PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")
    target_compile_definitions(AnalyserSelfTest PRIVATE ${CHOUCHOU_ANALYSER_TEST_DEFS})
    target_link_libraries(AnalyserSelfTest PRIVATE
        juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

    juce_add_console_app(SpectrumAccuracyTest PRODUCT_NAME "SpectrumAccuracyTest")
    juce_generate_juce_header(SpectrumAccuracyTest)
    target_sources(SpectrumAccuracyTest PRIVATE Tools/SpectrumAccuracyTest/main.cpp ${CHOUCHOU_ANALYSER_SOURCES})
    target_include_directories(SpectrumAccuracyTest PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")
    target_compile_definitions(SpectrumAccuracyTest PRIVATE ${CHOUCHOU_ANALYSER_TEST_DEFS})
    target_link_libraries(SpectrumAccuracyTest PRIVATE
        juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

    juce_add_console_app(AnalyserEditorSnapshot PRODUCT_NAME "AnalyserEditorSnapshot")
    juce_generate_juce_header(AnalyserEditorSnapshot)
    target_sources(AnalyserEditorSnapshot PRIVATE Tools/EditorSnapshot/main.cpp ${CHOUCHOU_ANALYSER_SOURCES})
    target_include_directories(AnalyserEditorSnapshot PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")
    target_compile_definitions(AnalyserEditorSnapshot PRIVATE ${CHOUCHOU_ANALYSER_TEST_DEFS})
    target_link_libraries(AnalyserEditorSnapshot PRIVATE
        juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
