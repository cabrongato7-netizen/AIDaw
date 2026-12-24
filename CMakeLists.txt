cmake_minimum_required(VERSION 3.22)
project(AIDaw VERSION 0.5.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)

# The JUCE commit that Tracktion Engine v3.2.0 is pinned to.
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 19edd538429c93d277bf95b55aaa7e3eb545f951)
FetchContent_MakeAvailable(JUCE)

FetchContent_Declare(tracktion
    GIT_REPOSITORY https://github.com/Tracktion/tracktion_engine.git
    GIT_TAG v3.2.0
    GIT_SHALLOW TRUE
    GIT_SUBMODULES ""
    SOURCE_SUBDIR modules)
FetchContent_MakeAvailable(tracktion)

juce_add_gui_app(AIDaw PRODUCT_NAME "AI DAW" VERSION ${PROJECT_VERSION})
target_sources(AIDaw PRIVATE Source/Main.cpp Source/AI/CredentialStore.cpp)
target_include_directories(AIDaw PRIVATE Source)

target_compile_definitions(AIDaw PRIVATE
    JUCE_WASAPI=1
    JUCE_DIRECTSOUND=1
    JUCE_ASIO=0
    JUCE_PLUGINHOST_VST3=1
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

if(MSVC)
    target_compile_options(AIDaw PRIVATE /bigobj)
endif()

target_link_libraries(AIDaw
    PRIVATE
        tracktion::tracktion_core
        tracktion::tracktion_engine
        tracktion::tracktion_graph
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_audio_processors
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_extra
        juce::juce_osc
    PUBLIC
        juce::juce_recommended_config_flags)
