cmake_minimum_required(VERSION 3.22)

# Without this the binaries only load on the macOS version they were built on
# or newer. It has to be set before project().
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Oldest macOS the binaries load on")

project(Earbud VERSION 0.2.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(EARBUD_BUILD_TESTS "Build unit tests" ON)
option(EARBUD_WARNINGS_AS_ERRORS "Treat warnings in Earbud's own sources as errors" OFF)
set(EARBUD_SANITIZER "" CACHE STRING "Sanitizer for the unit tests: empty, address (ASan + UBSan) or thread")
set_property(CACHE EARBUD_SANITIZER PROPERTY STRINGS "" address thread)

add_subdirectory(libs/JUCE)

set(EARBUD_SOURCES
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/dsp/AWeighting.cpp
    src/dsp/SplEstimator.cpp
    src/dsp/ExposureTracker.cpp
    src/dsp/AutoMute.cpp
    src/calibration/CalibrationManager.cpp
    src/calibration/ToneGenerator.cpp
    src/calibration/CalibrationProfile.cpp
    src/gui/SplMeter.cpp
    src/gui/ExposureMeter.cpp
    src/gui/CalibrationPanel.cpp
    src/gui/WarningOverlay.cpp
    src/gui/LookAndFeel.cpp
)
list(TRANSFORM EARBUD_SOURCES PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")

# JUCE compiles its modules as part of each target that uses them. Warnings as
# errors therefore go on Earbud's own files, not on the target.
function(earbud_warnings_as_errors)
    if(EARBUD_WARNINGS_AS_ERRORS)
        if(MSVC)
            set_property(SOURCE ${ARGN} APPEND PROPERTY COMPILE_OPTIONS /WX)
        else()
            set_property(SOURCE ${ARGN} APPEND PROPERTY COMPILE_OPTIONS -Werror)
        endif()
    endif()
endfunction()

juce_add_plugin(Earbud
    COMPANY_NAME           "EarbudAudio"
    PLUGIN_MANUFACTURER_CODE Erba
    PLUGIN_CODE             Erbd
    FORMATS                 VST3 AU Standalone
    PRODUCT_NAME            "Earbud"
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
)

target_sources(Earbud PRIVATE ${EARBUD_SOURCES})
earbud_warnings_as_errors(${EARBUD_SOURCES})

target_include_directories(Earbud PRIVATE src)

target_link_libraries(Earbud
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

target_compile_definitions(Earbud PUBLIC
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
)

if(EARBUD_BUILD_TESTS)
    enable_testing()
    add_subdirectory(test)
endif()
