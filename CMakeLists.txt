cmake_minimum_required(VERSION 3.22)

project(UkeIt VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(JUCE_PATH "" CACHE PATH "Optional path to local JUCE 8 checkout")

if(JUCE_PATH AND EXISTS "${JUCE_PATH}/CMakeLists.txt")
    add_subdirectory("${JUCE_PATH}" "${CMAKE_CURRENT_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.18-security
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

if(APPLE)
    set(UKEIT_FORMATS AU VST3 Standalone)
else()
    set(UKEIT_FORMATS VST3 Standalone)
endif()

juce_add_plugin(UkeIt
    COMPANY_NAME "Kavea Musik"
    BUNDLE_ID "com.kaveamusik.ukeit"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Kave
    PLUGIN_CODE UkeI
    FORMATS ${UKEIT_FORMATS}
    PRODUCT_NAME "UkeIt"
)

juce_add_binary_data(UkeItAssets
    SOURCES
        Assets/IRs/KoaConcert.wav
        Assets/IRs/KukiTamanu8.wav
        Assets/IRs/ResonatorBanjo.wav
)

target_sources(UkeIt
    PRIVATE
        Source/PluginProcessor.h
        Source/PluginProcessor.cpp
        Source/PluginEditor.h
        Source/PluginEditor.cpp
        Source/StrumEngine/UkeItCookIslandsStrummer.h
        Source/StrumEngine/UkeItCookIslandsStrummer.cpp
)

target_compile_definitions(UkeIt
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(UkeIt
    PRIVATE
        UkeItAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
