# chouchoucouper — Audio Pixel Editor (ARA 2 sample editor).
cmake_minimum_required(VERSION 3.22)
project(chouchoucouper VERSION 1.0.0)

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/chouchou.cmake")

# Plugplugin2 already registers the ARA SDK when the whole pack is configured.
if(NOT TARGET juce_ara_sdk)
    juce_set_ara_sdk_path("${CHOUCHOU_ARA_SDK_DIR}")
endif()

juce_add_plugin(chouchoucouper
    COMPANY_NAME "chouchou"
    BUNDLE_ID "com.chouchou.chouchoucouper"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${CHOUCHOU_COPY_AFTER_BUILD}
    PLUGIN_MANUFACTURER_CODE ChoU
    PLUGIN_CODE cCpr
    FORMATS ${CHOUCHOU_PLUGIN_FORMATS}
    AAX_CATEGORY Effect
    PRODUCT_NAME "chouchoucouper"
    DESCRIPTION "Audio Pixel Editor: ARA 2 sample-accurate waveform editing"
    VST3_CATEGORIES Fx Tools
    IS_ARA_EFFECT TRUE)

juce_generate_juce_header(chouchoucouper)

set(CHOUCHOU_COUPER_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/SampleDocument.cpp
    Source/EditingEngine.cpp
    Source/Expression.cpp
    Source/FormulaEngine.cpp
    Source/FeatureAnalysis.cpp
    Source/SelectionEngine.cpp
    Source/PixelOps.cpp
    Source/PreviewSession.cpp
    Source/OperationSequencer.cpp
    Source/InspectorPanel.cpp
    Source/AraSupport.cpp
    Source/WaveNavigation.cpp
    Source/TransportSync.cpp
    Source/WaveView.cpp)

target_sources(chouchoucouper PRIVATE ${CHOUCHOU_COUPER_SOURCES})

chouchou_plugin_defaults(chouchoucouper)

target_link_libraries(chouchoucouper
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_audio_processors_headless
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(APPLE)
    target_compile_options(chouchoucouper PRIVATE -Wno-deprecated-declarations)
endif()

if(CHOUCHOU_BUILD_TESTS)
    juce_add_console_app(CouperSelfTest PRODUCT_NAME "CouperSelfTest")
    juce_generate_juce_header(CouperSelfTest)
    target_sources(CouperSelfTest PRIVATE
        Tools/CouperSelfTest/main.cpp
        Source/SampleDocument.cpp
        Source/EditingEngine.cpp
        Source/Expression.cpp
        Source/FormulaEngine.cpp
        Source/FeatureAnalysis.cpp
        Source/SelectionEngine.cpp
        Source/PixelOps.cpp
        Source/PreviewSession.cpp
        Source/OperationSequencer.cpp
        Source/WaveNavigation.cpp
        Source/TransportSync.cpp)
    target_include_directories(CouperSelfTest PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")
    target_compile_definitions(CouperSelfTest PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(CouperSelfTest PRIVATE
        juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
