cmake_minimum_required(VERSION 3.22)
project(PromptMIDI VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
  add_subdirectory(JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.8 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()
juce_add_plugin(PromptMIDI COMPANY_NAME "Prompt MIDI" BUNDLE_ID com.promptmidi.generator
  PLUGIN_MANUFACTURER_CODE Pmda PLUGIN_CODE Pmd1 FORMATS VST3 Standalone
  PRODUCT_NAME "Prompt MIDI" IS_SYNTH TRUE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS TRUE COPY_PLUGIN_AFTER_BUILD FALSE NEEDS_CURL TRUE)
target_sources(PromptMIDI PRIVATE Source/Plugin.cpp)
target_compile_definitions(PromptMIDI PUBLIC JUCE_WEB_BROWSER=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(PromptMIDI PRIVATE juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_basics PUBLIC juce::juce_recommended_config_flags)
