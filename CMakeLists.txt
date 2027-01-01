cmake_minimum_required(VERSION 3.22)
project(noteT0T0 VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)
FetchContent_Declare(
  JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 8.0.8
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(noteT0T0
  COMPANY_NAME "noteT0T0"
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT TRUE
  IS_MIDI_EFFECT FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
  PLUGIN_MANUFACTURER_CODE NtT0
  PLUGIN_CODE NtT0
  FORMATS VST3 AU Standalone
  PRODUCT_NAME "noteT0T0")

target_sources(noteT0T0 PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginProcessor.h
  Source/PluginEditor.cpp
  Source/PluginEditor.h
  Source/Core/Types.h
  Source/Core/CircularAudioBuffer.h
  Source/Core/LockFreeMidiQueue.h
  Source/DSP/AnalysisWorker.cpp
  Source/DSP/AnalysisWorker.h
  Source/DSP/CQTProcessor.cpp
  Source/DSP/CQTProcessor.h
  Source/Export/MidiExporter.cpp
  Source/Export/MidiExporter.h)

target_compile_definitions(noteT0T0
  PUBLIC JUCE_WEB_BROWSER=0
         JUCE_USE_CURL=0
         JUCE_VST3_CAN_REPLACE_VST2=0
         JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(noteT0T0
  PRIVATE juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags
         juce::juce_recommended_warning_flags)

juce_generate_juce_header(noteT0T0)

enable_testing()
