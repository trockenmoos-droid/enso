cmake_minimum_required(VERSION 3.22)

project(ENSO VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

# ---------------------------------------------------------------------------
# JUCE: either a local checkout (-DJUCE_DIR=/path/to/JUCE) or fetched 8.0.15
# ---------------------------------------------------------------------------
if(DEFINED JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE")
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.15
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(ENSO
    COMPANY_NAME                "trockenmoos"
    COMPANY_WEBSITE             "https://www.trockenmoos.com"
    BUNDLE_ID                   "com.trockenmoos.enso"
    PLUGIN_MANUFACTURER_CODE    Trkm
    PLUGIN_CODE                 Enso
    PRODUCT_NAME                "ENSO"
    DESCRIPTION                 "Circular ink-brush drum machine"
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Instrument Drum
    FORMATS                     VST3 Standalone)

juce_add_binary_data(ENSOAssets
    SOURCES
        Resources/vortex.png
        Resources/spiral.png
        Resources/drybrush.png)

target_sources(ENSO PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Stroke.cpp
    Source/Voices.cpp
    Source/Presets.cpp
    Source/InkLook.cpp
    Source/RingCanvas.cpp
    Source/MidiExport.cpp)

target_compile_definitions(ENSO PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    ENSO_VERSION_STRING="${PROJECT_VERSION}")

target_link_libraries(ENSO
    PRIVATE
        ENSOAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Headless render test (Linux CI / local): renders a few bars of every preset to WAV
option(ENSO_BUILD_RENDER_TEST "Build the offline render test" OFF)
if(ENSO_BUILD_RENDER_TEST)
    juce_add_console_app(ENSORenderTest PRODUCT_NAME "ENSORenderTest")
    target_sources(ENSORenderTest PRIVATE
        Tests/RenderTest.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/Stroke.cpp
        Source/Voices.cpp
        Source/Presets.cpp
        Source/InkLook.cpp
        Source/RingCanvas.cpp
        Source/MidiExport.cpp)
    target_compile_definitions(ENSORenderTest PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 ENSO_RENDER_TEST=1
        JucePlugin_Name="ENSO" JucePlugin_VersionString="${PROJECT_VERSION}"
        ENSO_VERSION_STRING="${PROJECT_VERSION}")
    target_link_libraries(ENSORenderTest PRIVATE
        ENSOAssets juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags)
endif()

if(MSVC)
    target_compile_options(ENSO PRIVATE /utf-8)
endif()
