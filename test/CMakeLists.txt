include(FetchContent)
FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG 05e10dfccc28c7f973727c54f850237d07d5e10f  # v3.5.2
)
FetchContent_MakeAvailable(Catch2)

set(EARBUD_TEST_SOURCES
    AWeightingTest.cpp
    SplEstimatorTest.cpp
    ExposureTrackerTest.cpp
    CalibrationTest.cpp
    AutoMuteTest.cpp
    TestMain.cpp
    ProcessorTest.cpp
    RealtimeSafetyTest.cpp
    AllocationCounter.cpp
    AllocationCounter.h
    TestHelpers.h
)
list(TRANSFORM EARBUD_TEST_SOURCES PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")

# The tests compile the plugin's sources directly, processor and editor
# included, so the processor can be driven the way a host drives it.
add_executable(EarbudTests ${EARBUD_TEST_SOURCES} ${EARBUD_SOURCES})
earbud_warnings_as_errors(${EARBUD_TEST_SOURCES})

# The tests compare floats exactly on purpose (bit-exact pass-through, exact zeros).
if(NOT MSVC)
    set_property(SOURCE ${EARBUD_TEST_SOURCES} APPEND PROPERTY COMPILE_OPTIONS -Wno-float-equal)
endif()

target_include_directories(EarbudTests PRIVATE ${CMAKE_SOURCE_DIR}/src)

target_link_libraries(EarbudTests PRIVATE
    Catch2::Catch2
    juce::juce_audio_processors
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
)

target_compile_definitions(EarbudTests PRIVATE
    JucePlugin_Name="Earbud"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_STANDALONE_APPLICATION=0
    JUCE_MODAL_LOOPS_PERMITTED=0
)

if(EARBUD_SANITIZER)
    if(MSVC)
        message(FATAL_ERROR "EARBUD_SANITIZER is only wired up for Clang and GCC")
    endif()

    if(EARBUD_SANITIZER STREQUAL "address")
        set(EARBUD_SANITIZER_FLAGS -fsanitize=address,undefined -fno-sanitize-recover=undefined)
    elseif(EARBUD_SANITIZER STREQUAL "thread")
        set(EARBUD_SANITIZER_FLAGS -fsanitize=thread)
    else()
        message(FATAL_ERROR "Unknown EARBUD_SANITIZER '${EARBUD_SANITIZER}'")
    endif()

    target_compile_options(EarbudTests PRIVATE ${EARBUD_SANITIZER_FLAGS} -fno-omit-frame-pointer -g)
    target_link_options(EarbudTests PRIVATE ${EARBUD_SANITIZER_FLAGS})
    # The allocation test replaces operator new, which the sanitizers also do.
    target_compile_definitions(EarbudTests PRIVATE EARBUD_SANITIZER_BUILD=1)
endif()

include(CTest)
list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)
catch_discover_tests(EarbudTests)
