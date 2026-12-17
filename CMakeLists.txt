cmake_minimum_required(VERSION 3.22)
project(Voda VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")   # Universal binary
endif()

# JUCE is downloaded automatically (or point JUCE_DIR at a local checkout)
include(FetchContent)
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

set(POLARIS_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND POLARIS_FORMATS AU)
endif()

juce_add_plugin(Voda
    COMPANY_NAME "Voda Audio"
    PRODUCT_NAME "VODA"
    BUNDLE_ID com.vodaaudio.voda
    PLUGIN_MANUFACTURER_CODE Vdau
    PLUGIN_CODE Vd6x
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE
    FORMATS ${POLARIS_FORMATS})

target_sources(Voda PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(Voda PRIVATE Source)

target_compile_definitions(Voda PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Voda
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------- tests
option(VODA_BUILD_TESTS "Build the VodaTests console app" ON)
if(VODA_BUILD_TESTS)
    juce_add_console_app(VodaTests PRODUCT_NAME "VodaTests")
    target_sources(VodaTests PRIVATE
        tests/plugin_test.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)
    target_include_directories(VodaTests PRIVATE Source)
    target_compile_definitions(VodaTests PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="VODA" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1)
    target_link_libraries(VodaTests PRIVATE juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
