cmake_minimum_required(VERSION 3.22)
project(ChordForge VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# JUCE: usa una copia local en ./JUCE si existe; si no, la descarga automáticamente.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(ChordForge
    COMPANY_NAME "ChordForge"
    BUNDLE_ID "com.chordforge.plugin"
    PLUGIN_MANUFACTURER_CODE Chfg
    PLUGIN_CODE Cfg1
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "ChordForge"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Generator
    AU_MAIN_TYPE kAudioUnitType_MusicDevice)

target_sources(ChordForge PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/MusicTheory.cpp
    Source/ChordDetector.cpp)

target_compile_definitions(ChordForge PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_USE_FLAC=1
    JUCE_USE_OGGVORBIS=1)

target_link_libraries(ChordForge
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# --- Pruebas del detector (opcional) -------------------------------------------
option(CHORDFORGE_TESTS "Compilar la prueba del detector" OFF)
if(CHORDFORGE_TESTS)
    juce_add_console_app(DetectorTest PRODUCT_NAME "DetectorTest")
    target_sources(DetectorTest PRIVATE Tests/DetectorTest.cpp Source/ChordDetector.cpp Source/MusicTheory.cpp)
    target_compile_definitions(DetectorTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_MP3AUDIOFORMAT=1)
    target_link_libraries(DetectorTest PRIVATE juce::juce_audio_formats juce::juce_dsp juce::juce_recommended_config_flags)
endif()

# Los textos de la interfaz llevan acentos: compilar como UTF-8 en Visual Studio
if(MSVC)
    target_compile_options(ChordForge PRIVATE /utf-8)
    if(TARGET DetectorTest)
        target_compile_options(DetectorTest PRIVATE /utf-8)
    endif()
endif()
