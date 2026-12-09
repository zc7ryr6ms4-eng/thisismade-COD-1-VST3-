cmake_minimum_required(VERSION 3.22)
project(Thisismade VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Windows: link the C++ runtime statically, so the plugin loads without the
# Visual C++ Redistributable being installed.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)   # universal binary
endif()

# JUCE is downloaded automatically at configure time.
# To use a local checkout instead: cmake -DDB33_JUCE_PATH=/path/to/JUCE ..
set(DB33_JUCE_PATH "" CACHE PATH "Optional local JUCE checkout")
if(DB33_JUCE_PATH)
    add_subdirectory(${DB33_JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(JUCE)
endif()

# CLAP: JUCE does not build this format itself, so the clap-juce-extensions (MIT) add it.
include(FetchContent)
FetchContent_Declare(clap-juce-extensions
    GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
    GIT_TAG        1a1f724153f7fe9960804b045d8d708f3eb29ac3)
FetchContent_MakeAvailable(clap-juce-extensions)

juce_add_plugin(Thisismade
    COMPANY_NAME            "thisismade"
    BUNDLE_ID               "de.thisismade.diodecomp"
    PLUGIN_MANUFACTURER_CODE Tism
    PLUGIN_CODE             Tm33
    PRODUCT_NAME            "thisismade COD-1"   # file name: "thisismade COD-1.vst3"
    PLUGIN_NAME             "thisismade COD-1"
    FORMATS                 VST3 AU Standalone
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES         Fx Dynamics
    AU_MAIN_TYPE            kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE)

# Embedded font (Inter, SIL Open Font License, see Resources/fonts/Inter-LICENSE.txt)
juce_add_binary_data(ThisismadeFonts SOURCES
    Resources/fonts/Inter-Light.otf
    Resources/fonts/Inter-Regular.otf
    Resources/fonts/Inter-Medium.otf)

target_sources(Thisismade PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(Thisismade PRIVATE Source)

target_compile_definitions(Thisismade PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

# Linux build without the optional X11 extension / audio-device dev packages
# (cursors, XRandR/Xinerama screen info, XRender, ALSA/JACK). Plugin works the same in a host.
option(THISISMADE_MINIMAL_LINUX_DEPS "Build on Linux without optional X11/ALSA dev headers" OFF)
if(THISISMADE_MINIMAL_LINUX_DEPS)
    target_compile_definitions(Thisismade PUBLIC
        JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0
        JUCE_ALSA=0 JUCE_JACK=0)
endif()

target_link_libraries(Thisismade
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        ThisismadeFonts
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Adds the target Thisismade_CLAP -> build/Thisismade_artefacts/Release/CLAP/thisismade COD-1.clap
clap_juce_extensions_plugin(TARGET Thisismade
    CLAP_ID "de.thisismade.diodecomp"
    CLAP_FEATURES audio-effect compressor limiter stereo mono
    CLAP_MANUAL_URL "https://github.com/zc7ryr6ms4-eng/thisismade-COD-1-VST3-"
    CLAP_SUPPORT_URL "https://github.com/zc7ryr6ms4-eng/thisismade-COD-1-VST3-")

# Framework-free DSP test (no JUCE needed): cmake --build . --target dsp_test
add_executable(dsp_test tests/dsp_test.cpp)
target_include_directories(dsp_test PRIVATE Source)
