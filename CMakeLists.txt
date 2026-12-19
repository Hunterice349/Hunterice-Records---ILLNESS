cmake_minimum_required(VERSION 3.22)
project(ILLNESS VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    # AU is supported only by Apple hosts; VST3 remains available on macOS.
    set(ILLNESS_PLUGIN_FORMATS VST3 AU Standalone)
else()
    set(ILLNESS_PLUGIN_FORMATS VST3 Standalone)
endif()

juce_add_plugin(ILLNESS
    COMPANY_NAME "Hunterice"
    BUNDLE_ID "com.hunterice.illness"
    PLUGIN_MANUFACTURER_CODE Hntr
    PLUGIN_CODE Illn
    FORMATS ${ILLNESS_PLUGIN_FORMATS}
    PRODUCT_NAME "ILLNESS"
    DESCRIPTION "Bio-horror synthesizer"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
)

# JuceHeader.h is generated explicitly for projects using the JUCE amalgamated header.
juce_generate_juce_header(ILLNESS)

# Embed the user-supplied chassis and knob PNGs into the plugin binary.
juce_add_binary_data(ILLNESS_ASSETS SOURCES
    Assets/Interface/Корпус.png
    Assets/Knobs/Крутилка.png
)

target_sources(ILLNESS PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)
target_compile_definitions(ILLNESS PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)
target_link_libraries(ILLNESS PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    ILLNESS_ASSETS
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)
