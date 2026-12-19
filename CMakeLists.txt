cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
project(dvd_bliss VERSION 0.14.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(BLISS_JUCE_DIR "" CACHE PATH "Optional checkout of JUCE 8.0.12")
if(BLISS_JUCE_DIR)
    add_subdirectory("${BLISS_JUCE_DIR}" JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.12
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(bliss_formats VST3 Standalone)
if(APPLE)
    list(APPEND bliss_formats AU)
endif()
set(bliss_manifest TRUE)
if(CMAKE_CROSSCOMPILING)
    set(bliss_manifest FALSE)
endif()
juce_add_plugin(dvd_bliss
    COMPANY_NAME DVD
    BUNDLE_ID audio.dvd.bliss
    PLUGIN_MANUFACTURER_CODE Dvds
    PLUGIN_CODE Blis
    FORMATS ${bliss_formats}
    PRODUCT_NAME "dvd.bliss"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    VST3_CATEGORIES Instrument Synth
    VST3_AUTO_MANIFEST ${bliss_manifest}
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(dvd_bliss PRIVATE Source/Plugin.cpp Source/Editor.cpp Source/MatrixEditor.cpp Source/DeviceEditor.cpp)
juce_add_binary_data(dvd_bliss_rom SOURCES Resources/rom.dat
    Resources/fonts/Inter-Medium.ttf Resources/fonts/Inter-SemiBold.ttf
    Resources/fonts/JetBrainsMono-Regular.ttf Resources/fonts/JetBrainsMono-Medium.ttf Resources/fonts/JetBrainsMono-Bold.ttf)

if(MSVC)
    target_compile_options(dvd_bliss PRIVATE /utf-8)
endif()
target_compile_definitions(dvd_bliss PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(dvd_bliss PRIVATE
    dvd_bliss_rom
    juce::juce_audio_utils juce::juce_recommended_config_flags)

option(BLISS_BUILD_SMOKE "Build processor integration test" OFF)
if(BLISS_BUILD_SMOKE)
    enable_testing()
    add_executable(bliss_smoke Tests/Smoke.cpp)
    target_include_directories(bliss_smoke PRIVATE "$<TARGET_PROPERTY:juce::juce_audio_utils,INTERFACE_INCLUDE_DIRECTORIES>")
    target_compile_definitions(bliss_smoke PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
    target_link_libraries(bliss_smoke PRIVATE dvd_bliss)
    add_test(NAME processor_smoke COMMAND bliss_smoke)
endif()

option(BLISS_BUILD_BURNER "Build the patch burner that writes Resources/rom.dat" OFF)
if(BLISS_BUILD_BURNER)
    add_executable(bliss_burner Tools/Burner.cpp)
    target_include_directories(bliss_burner PRIVATE "$<TARGET_PROPERTY:juce::juce_audio_utils,INTERFACE_INCLUDE_DIRECTORIES>")
    target_compile_definitions(bliss_burner PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
    target_link_libraries(bliss_burner PRIVATE dvd_bliss)
endif()
