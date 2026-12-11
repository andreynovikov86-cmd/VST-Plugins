cmake_minimum_required(VERSION 3.22)
if(APPLE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS")
  set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "Architectures")
endif()
project(MixComp VERSION 0.2.15 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(MIXCOMP_JUCE_PATH "" CACHE PATH "Local JUCE 8 checkout")
option(MIXCOMP_BUILD_TESTS "Build DSP and plugin regression checks" ON)
if(MIXCOMP_JUCE_PATH)
  add_subdirectory("${MIXCOMP_JUCE_PATH}" "${CMAKE_BINARY_DIR}/JUCE")
else()
  include(FetchContent)
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/JUCE.tar.gz")
    set(juce_archive "${CMAKE_CURRENT_SOURCE_DIR}/third_party/JUCE.tar.gz")
  else()
    set(juce_archive "https://github.com/juce-framework/JUCE/archive/dabd5ad13cd869cba41046947fffc8e5ce5cd662.tar.gz")
  endif()
  FetchContent_Declare(JUCE
    URL "${juce_archive}"
    URL_HASH SHA256=302949ee39f8fce798ee2bbd30445f8f31a4ecf4643463c68c54882020e16c13)
  FetchContent_MakeAvailable(JUCE)
endif()
include(cmake/ProportionalVST3.cmake)
set(formats VST3)
if(APPLE)
  list(APPEND formats AU)
endif()
juce_add_plugin(MixComp
  COMPANY_NAME "Andrey Novikov" BUNDLE_ID "com.andreynovikov.mixcomp"
  PLUGIN_MANUFACTURER_CODE AnNv PLUGIN_CODE MxCo PRODUCT_NAME "MixComp"
  DESCRIPTION "Digital compressor with Stereo, Dual Mono and Mid/Side processing"
  FORMATS ${formats} IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE EDITOR_WANTS_KEYBOARD_FOCUS FALSE COPY_PLUGIN_AFTER_BUILD FALSE
  VST3_CATEGORIES Fx Dynamics AU_MAIN_TYPE kAudioUnitType_Effect AU_SANDBOX_SAFE TRUE)
set(sources Source/PluginProcessor.cpp Source/PluginProcessor.h
  Source/PluginEditor.cpp Source/PluginEditor.h Source/CompressorEngine.cpp Source/CompressorEngine.h
  Source/ChannelParameters.h Source/UISettings.h)
juce_add_binary_data(MixCompMaterials SOURCES Assets/Materials.png)
target_sources(MixComp PRIVATE ${sources})
target_compile_definitions(MixComp PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MixComp PRIVATE MixCompMaterials juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
if(MIXCOMP_BUILD_TESTS)
  enable_testing()
  juce_add_console_app(MixCompTests PRODUCT_NAME "MixCompTests")
  target_sources(MixCompTests PRIVATE Tests/PluginTests.cpp Tests/ResizeHost.mm ${sources})
  target_compile_definitions(MixCompTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_PLUGINHOST_VST3=1 MIXCOMP_TESTING=1 JUCE_MODAL_LOOPS_PERMITTED=1)
  target_link_libraries(MixCompTests PRIVATE MixCompMaterials juce::juce_audio_utils juce::juce_recommended_config_flags)
  add_test(NAME MixCompRegression COMMAND MixCompTests)
endif()
