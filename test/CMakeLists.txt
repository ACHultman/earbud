include(FetchContent)
FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.5.2
)
FetchContent_MakeAvailable(Catch2)

add_executable(EarbudTests
    TestMain.cpp
    AWeightingTest.cpp
    SplEstimatorTest.cpp
    ExposureTrackerTest.cpp
    CalibrationProfileTest.cpp
    AutoMuteTest.cpp

    # DSP sources under test
    ${CMAKE_SOURCE_DIR}/src/dsp/AWeighting.cpp
    ${CMAKE_SOURCE_DIR}/src/dsp/SplEstimator.cpp
    ${CMAKE_SOURCE_DIR}/src/dsp/ExposureTracker.cpp
    ${CMAKE_SOURCE_DIR}/src/dsp/AutoMute.cpp
    ${CMAKE_SOURCE_DIR}/src/calibration/CalibrationProfile.cpp
)

target_include_directories(EarbudTests PRIVATE ${CMAKE_SOURCE_DIR}/src)

target_link_libraries(EarbudTests PRIVATE
    Catch2::Catch2WithMain
    juce::juce_audio_basics
    juce::juce_dsp
    juce::juce_core
)

target_compile_definitions(EarbudTests PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_STANDALONE_APPLICATION=0
)

include(CTest)
include(Catch)
catch_discover_tests(EarbudTests)
