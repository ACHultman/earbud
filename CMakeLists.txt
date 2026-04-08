cmake_minimum_required(VERSION 3.22)
project(Earbud VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(libs/JUCE)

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

target_sources(Earbud PRIVATE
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

target_include_directories(Earbud PRIVATE src)

target_link_libraries(Earbud
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

target_compile_definitions(Earbud PUBLIC
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

option(EARBUD_BUILD_TESTS "Build unit tests" ON)
if(EARBUD_BUILD_TESTS)
    enable_testing()
    add_subdirectory(test)
endif()
