# =============================================================================
#  CORROTTI BITCRUSH - CMake project (JUCE 8)
#
#  Windows / Visual Studio 2022:
#     cmake -B build -G "Visual Studio 17 2022" -A x64
#     cmake --build build --config Release --target CorrottiBitcrush_VST3
#
#  JUCE is taken (in this order) from:
#     1. -DCORROTTI_JUCE_PATH=C:/path/to/JUCE
#     2. a "JUCE" folder next to this file
#     3. automatic download of JUCE 8.0.4 from GitHub (needs git + internet)
# =============================================================================
cmake_minimum_required(VERSION 3.22)

project(CORROTTI_BITCRUSH VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# Static MSVC runtime: the .vst3 works without installing the VC++ redistributable
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(CORROTTI_BUILD_TESTS          "Build the offline DSP test-suite"                                  ON)
option(CORROTTI_COPY_TO_VST3_FOLDER  "Copy the .vst3 to the system VST3 folder after build (admin rights)" OFF)
option(CORROTTI_LINUX_MINIMAL_DEPS   "Linux CI only: build without ALSA/JACK/Xrandr/Xinerama/Xcursor"     OFF)
option(CORROTTI_BUILD_HARNESS        "Developer tool: headless plug-in harness + GUI screenshots"        OFF)
option(CORROTTI_BUILD_HOSTCHECK      "Developer tool: loads the built .vst3 through JUCE's VST3 host"      OFF)
set(CORROTTI_JUCE_PATH "" CACHE PATH "Path to a local JUCE 8 checkout (empty = auto download)")

# ----------------------------------------------------------------------------- JUCE
if(CORROTTI_JUCE_PATH)
    add_subdirectory("${CORROTTI_JUCE_PATH}" "${CMAKE_BINARY_DIR}/JUCE")
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ----------------------------------------------------------------------------- plug-in
juce_add_plugin(CorrottiBitcrush
    PRODUCT_NAME                "CORROTTI BITCRUSH"
    COMPANY_NAME                "Corrotti Audio"
    BUNDLE_ID                   "com.corrotti.bitcrush"
    DESCRIPTION                 "Professional bitcrusher and digital glitch processor"
    PLUGIN_MANUFACTURER_CODE    Crtt
    PLUGIN_CODE                 Cbc1
    FORMATS                     VST3 Standalone
    VST3_CATEGORIES             Fx Distortion
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     ${CORROTTI_COPY_TO_VST3_FOLDER})

juce_add_binary_data(CorrottiBitcrushAssets
    HEADER_NAME CorrottiAssets.h
    NAMESPACE   CorrottiAssets
    SOURCES
        Resources/background.jpg
        Resources/fonts/mono_bold.ttf
        Resources/fonts/mono_regular.ttf)

set(CORROTTI_DSP_SOURCES
    Source/dsp/Engine.cpp
    Source/core/ParamSpecs.cpp
    Source/core/FactoryPresets.cpp
    Source/core/Randomizer.cpp)

set(CORROTTI_PLUGIN_SOURCES
    Source/plugin/PluginProcessor.cpp
    Source/plugin/PluginEditor.cpp
    Source/plugin/PresetManager.cpp
    Source/gui/Theme.cpp
    Source/gui/Widgets.cpp
    Source/gui/Displays.cpp
    Source/gui/PresetBar.cpp
    Source/gui/Pages.cpp)

target_sources(CorrottiBitcrush PRIVATE ${CORROTTI_DSP_SOURCES} ${CORROTTI_PLUGIN_SOURCES})

target_compile_definitions(CorrottiBitcrush PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1)

if(CORROTTI_LINUX_MINIMAL_DEPS AND UNIX AND NOT APPLE)
    target_compile_definitions(CorrottiBitcrush PUBLIC
        JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
endif()

target_link_libraries(CorrottiBitcrush
    PRIVATE
        CorrottiBitcrushAssets
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

# ----------------------------------------------------------------------------- tests
if(CORROTTI_BUILD_TESTS)
    add_executable(corrotti_dsp_tests tests/dsp_tests.cpp ${CORROTTI_DSP_SOURCES})
    enable_testing()
    add_test(NAME corrotti_dsp_tests COMMAND corrotti_dsp_tests)
endif()

if(CORROTTI_BUILD_HARNESS)
    juce_add_console_app(CorrottiHarness PRODUCT_NAME "CorrottiHarness")
    target_sources(CorrottiHarness PRIVATE tests/plugin_harness.cpp ${CORROTTI_DSP_SOURCES} ${CORROTTI_PLUGIN_SOURCES})
    target_compile_definitions(CorrottiHarness PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        "JucePlugin_Name=\"CORROTTI BITCRUSH\""
        "JucePlugin_VersionString=\"${PROJECT_VERSION}\"")
    if(CORROTTI_LINUX_MINIMAL_DEPS AND UNIX AND NOT APPLE)
        target_compile_definitions(CorrottiHarness PRIVATE JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
    endif()
    target_link_libraries(CorrottiHarness PRIVATE
        CorrottiBitcrushAssets juce::juce_audio_processors juce::juce_gui_basics juce::juce_recommended_config_flags)
endif()

if(CORROTTI_BUILD_HOSTCHECK)
    juce_add_console_app(CorrottiHostCheck PRODUCT_NAME "CorrottiHostCheck")
    target_sources(CorrottiHostCheck PRIVATE tests/vst3_host_check.cpp)
    target_compile_definitions(CorrottiHostCheck PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    if(CORROTTI_LINUX_MINIMAL_DEPS AND UNIX AND NOT APPLE)
        target_compile_definitions(CorrottiHostCheck PRIVATE JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
    endif()
    target_link_libraries(CorrottiHostCheck PRIVATE juce::juce_audio_processors juce::juce_gui_basics juce::juce_recommended_config_flags)
endif()
