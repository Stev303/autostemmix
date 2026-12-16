cmake_minimum_required(VERSION 3.22)
project(AutoStemFix VERSION 3.1.1)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(AutoStemFix
    COMPANY_NAME "StudioDSP"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE StDp
    PLUGIN_CODE AsFx
    FORMATS VST3
    PRODUCT_NAME "AutoStemFix"
)

target_sources(AutoStemFix
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
)

target_compile_definitions(AutoStemFix
    PUBLIC
        JUCE_DIRECT2D=0
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_USE_WINRT_MIDI=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(AutoStemFix
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
)
