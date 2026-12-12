cmake_minimum_required(VERSION 3.22)
project(MixDelay VERSION 0.1.2 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
  add_compile_options(/utf-8)
endif()
if(APPLE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS")
  set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "Architecture")
endif()
set(MIXDELAY_JUCE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/JUCE" CACHE PATH "JUCE checkout")
add_subdirectory("${MIXDELAY_JUCE_PATH}" "${CMAKE_BINARY_DIR}/JUCE")
include(cmake/ProportionalVST3.cmake)
set(formats VST3 Standalone)
if(APPLE)
  list(APPEND formats AU)
endif()
juce_add_plugin(MixDelay COMPANY_NAME "Andrey Novikov" BUNDLE_ID "audio.andreynovikov.mixdelay"
  PLUGIN_MANUFACTURER_CODE AnNv PLUGIN_CODE MxDl PRODUCT_NAME "MixDelay"
  FORMATS ${formats} IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE COPY_PLUGIN_AFTER_BUILD FALSE
  VST3_CATEGORIES Fx Delay AU_MAIN_TYPE kAudioUnitType_Effect
  MICROPHONE_PERMISSION_ENABLED TRUE MICROPHONE_PERMISSION_TEXT "Audio input for MixDelay auditioning.")
set(sources Source/Engine.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/UserPresets.cpp)
target_sources(MixDelay PRIVATE ${sources})
target_compile_definitions(MixDelay PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MixDelay PRIVATE juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
enable_testing()
juce_add_console_app(MixDelayTests PRODUCT_NAME "MixDelayTests")
target_sources(MixDelayTests PRIVATE Tests/Tests.cpp ${sources})
target_compile_definitions(MixDelayTests PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MixDelayTests PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
add_test(NAME MixDelayRegression COMMAND MixDelayTests)
set_tests_properties(MixDelayRegression PROPERTIES ENVIRONMENT "MIXDELAY_PRESETS_DIR=${CMAKE_CURRENT_BINARY_DIR}/user-presets-test")

add_executable(MixDelayReverbTests Tests/ReverbProbe.cpp Source/Engine.cpp)
add_test(NAME ReverbStructure COMMAND MixDelayReverbTests)

add_executable(MixDelayCharacterTests Tests/CharacterProbe.cpp Source/Engine.cpp)
add_test(NAME PlexReferenceAnchors COMMAND MixDelayCharacterTests)


add_executable(MixDelayStereoPairTests Tests/StereoPairs.cpp Source/Engine.cpp)
add_test(NAME StereoPairContract COMMAND MixDelayStereoPairTests)

add_executable(MixDelayTapeTests Tests/TapeProbe.cpp Source/Engine.cpp)
add_test(NAME StudioTapeAnchors COMMAND MixDelayTapeTests)

add_executable(MixDelayRepeatTests Tests/RepeatProbe.cpp Source/Engine.cpp)
add_test(NAME RepeatEvolution COMMAND MixDelayRepeatTests)
