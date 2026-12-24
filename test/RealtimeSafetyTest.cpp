#include <catch2/catch_test_macros.hpp>
#include "AllocationCounter.h"
#include "PluginProcessor.h"
#include "TestHelpers.h"

// The sanitizer builds install their own allocator, so these tests are left out there.
#if ! defined(EARBUD_SANITIZER_BUILD)

TEST_CASE("The allocation counter works", "[realtime]")
{
    int counted = 0, countedWithMalloc = 0;
    {
        const alloccounter::Guard guard;
        // Through volatile pointers, so the compiler cannot elide the pairs.
        static int* volatile newSink = nullptr;
        newSink = new int[64];
        delete[] newSink;
        counted = guard.count();

        static void* volatile mallocSink = nullptr;
        mallocSink = std::malloc(64);
        std::free(mallocSink);
        countedWithMalloc = guard.count();
    }
    CHECK(counted == 1);
    CHECK(countedWithMalloc == (alloccounter::seesMalloc() ? 2 : 1));
}

TEST_CASE("processBlock does not allocate", "[realtime]")
{
    EarbudProcessor processor;
    processor.setRateAndBufferSizeDetails(48000.0, 256);
    processor.prepareToPlay(48000.0, 256);
    processor.setCalibrationProfile(CalibrationManager::makeProfile(94.0f));
    processor.apvts.getParameter("autoMuteEnabled")->setValueNotifyingHost(1.0f);

    juce::MidiBuffer midi;

    // Block sizes below, at and far above what prepareToPlay was told, with
    // the weighting, time constant, mute and calibration all changing state.
    std::vector<juce::AudioBuffer<float>> blocks;
    for (int size : { 1, 17, 256, 512, 513, 4096, 20000 })
        blocks.push_back(testhelpers::makeSine(1000.0, 0.9, 48000.0, size, 2));

    auto* aWeighting = processor.apvts.getRawParameterValue("aWeightingEnabled");
    auto* integration = processor.apvts.getRawParameterValue("integrationTime");
    auto* threshold = processor.apvts.getRawParameterValue("autoMuteThreshold");

    int counted = 0;
    {
        const alloccounter::Guard guard;

        for (int pass = 0; pass < 8; ++pass)
        {
            aWeighting->store(pass % 2 == 0 ? 1.0f : 0.0f);
            integration->store(pass % 4 < 2 ? 0.0f : 1.0f);
            threshold->store(pass % 3 == 0 ? 85.0f : 130.0f);

            if (pass == 3)
                processor.getCalibrationManager().startCalibration();
            if (pass == 5)
                processor.getCalibrationManager().cancelCalibration();

            for (auto& block : blocks)
                processor.processBlock(block, midi);
        }

        counted = guard.count();
    }

    CHECK(counted == 0);
    CHECK(processor.currentDosePercent.load() > 0.0f);
}

#endif
