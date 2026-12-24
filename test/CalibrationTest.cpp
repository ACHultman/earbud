#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include "calibration/CalibrationManager.h"
#include "calibration/CalibrationProfile.h"
#include "TestHelpers.h"

using Catch::Matchers::WithinAbs;

TEST_CASE("CalibrationProfile serialization round-trip", "[calibration]")
{
    CalibrationProfile original;
    original.name = "HD600";
    original.offsetDb = 117.01f;
    original.calibrationFrequencyHz = 1000.0f;
    original.calibrationLevelDbfs = -20.0f;
    original.measuredSplDb = 94.0f;
    original.notes = "Test profile";
    original.calibrated = true;

    const auto restored = CalibrationProfile::fromVar(juce::JSON::parse(juce::JSON::toString(original.toVar())));

    CHECK(restored.name == "HD600");
    CHECK_THAT(static_cast<double>(restored.offsetDb), WithinAbs(117.01, 0.001));
    CHECK_THAT(static_cast<double>(restored.calibrationFrequencyHz), WithinAbs(1000.0, 0.001));
    CHECK_THAT(static_cast<double>(restored.calibrationLevelDbfs), WithinAbs(-20.0, 0.001));
    CHECK_THAT(static_cast<double>(restored.measuredSplDb), WithinAbs(94.0, 0.001));
    CHECK(restored.notes == "Test profile");
    CHECK(restored.calibrated);
}

TEST_CASE("CalibrationProfile defaults to uncalibrated", "[calibration]")
{
    const CalibrationProfile p;
    CHECK(p.offsetDb == 0.0f);
    CHECK_FALSE(p.calibrated);
    CHECK(p.name.isEmpty());

    CHECK_FALSE(CalibrationProfile::fromVar(juce::var()).calibrated);
    CHECK_FALSE(CalibrationProfile::fromVar(juce::JSON::parse("{\"offsetDb\": \"not a number\"}")).calibrated);
}

TEST_CASE("A profile without the calibrated flag is calibrated if its offset is non-zero", "[calibration]")
{
    CHECK(CalibrationProfile::fromVar(juce::JSON::parse("{\"name\":\"old\",\"offsetDb\":114.0}")).calibrated);
    CHECK_FALSE(CalibrationProfile::fromVar(juce::JSON::parse("{\"name\":\"old\",\"offsetDb\":0.0}")).calibrated);
}

TEST_CASE("The offset maps the tone's RMS level to the SPL that was measured", "[calibration]")
{
    // The tone peaks at -20 dBFS, so its RMS level is -23.01 dBFS. If that
    // measures 94 dB SPL, 0 dBFS RMS is 117.01 dB SPL.
    const auto profile = CalibrationManager::makeProfile(94.0f);
    CHECK(profile.calibrated);
    CHECK_THAT(static_cast<double>(profile.offsetDb), WithinAbs(117.0103, 0.001));
    CHECK_THAT(static_cast<double>(profile.measuredSplDb), WithinAbs(94.0, 1e-6));
    CHECK_THAT(static_cast<double>(CalibrationManager::kCalibrationToneRmsLevel), WithinAbs(-23.0103, 0.001));
}

TEST_CASE("The calibration tone is 1 kHz at -20 dBFS peak for 3 seconds", "[calibration]")
{
    for (double sampleRate : { 44100.0, 48000.0, 96000.0 })
    {
        INFO("sample rate " << sampleRate);
        CalibrationManager manager;
        manager.prepareToPlay(sampleRate);

        const int blockSize = 441;
        juce::AudioBuffer<float> block(2, blockSize);

        // Idle: the buffer is left alone.
        juce::FloatVectorOperations::fill(block.getWritePointer(0), 0.25f, blockSize);
        CHECK_FALSE(manager.processBlock(block));
        CHECK(block.getSample(0, 100) == 0.25f);
        CHECK(manager.getState() == CalibrationState::Idle);

        manager.startCalibration();
        CHECK(manager.getState() == CalibrationState::Idle);    // nothing happens until audio runs

        std::vector<float> tone;
        int crossings = 0;
        float previous = 0.0f;

        while (true)
        {
            juce::FloatVectorOperations::fill(block.getWritePointer(0), 0.25f, blockSize);
            juce::FloatVectorOperations::fill(block.getWritePointer(1), 0.25f, blockSize);

            if (! manager.processBlock(block))
                break;

            for (int i = 0; i < blockSize; ++i)
            {
                const float x = block.getSample(0, i);
                REQUIRE(x == block.getSample(1, i));
                if (previous < 0.0f && x >= 0.0f)
                    ++crossings;
                previous = x;
                tone.push_back(x);
            }

            REQUIRE(tone.size() < static_cast<size_t>(4.0 * sampleRate));
        }

        CHECK(manager.getState() == CalibrationState::Complete);
        CHECK(manager.getProgress() == 1.0f);

        // The last block is zero-padded after the tone ends.
        const auto toneSamples = static_cast<size_t>(3.0 * sampleRate);
        REQUIRE(tone.size() >= toneSamples);
        CHECK(tone.size() - toneSamples < static_cast<size_t>(blockSize));
        for (size_t i = toneSamples; i < tone.size(); ++i)
            REQUIRE(tone[i] == 0.0f);

        double sumSquares = 0.0;
        float peak = 0.0f;
        for (size_t i = 0; i < toneSamples; ++i)
        {
            sumSquares += static_cast<double>(tone[i]) * static_cast<double>(tone[i]);
            peak = std::max(peak, std::abs(tone[i]));
        }

        CHECK_THAT(20.0 * std::log10(static_cast<double>(peak)), WithinAbs(-20.0, 0.01));
        CHECK_THAT(10.0 * std::log10(sumSquares / static_cast<double>(toneSamples)),
                   WithinAbs(static_cast<double>(CalibrationManager::kCalibrationToneRmsLevel), 0.001));
        CHECK(std::abs(crossings - 3000) <= 1);

        // Dismissing a finished calibration takes effect at once.
        manager.cancelCalibration();
        CHECK(manager.getState() == CalibrationState::Idle);
    }
}

TEST_CASE("Cancelling stops the tone on the next block", "[calibration]")
{
    CalibrationManager manager;
    manager.prepareToPlay(48000.0);
    juce::AudioBuffer<float> block(2, 512);
    block.clear();

    manager.startCalibration();
    REQUIRE(manager.processBlock(block));
    CHECK(manager.getState() == CalibrationState::PlayingTone);
    CHECK(manager.getProgress() > 0.0f);

    manager.cancelCalibration();
    juce::FloatVectorOperations::fill(block.getWritePointer(0), 0.25f, 512);
    CHECK_FALSE(manager.processBlock(block));
    CHECK(block.getSample(0, 0) == 0.25f);
    CHECK(manager.getState() == CalibrationState::Idle);
}

TEST_CASE("A sample-rate change abandons a tone in progress", "[calibration]")
{
    CalibrationManager manager;
    manager.prepareToPlay(48000.0);
    juce::AudioBuffer<float> block(2, 512);
    block.clear();

    manager.startCalibration();
    REQUIRE(manager.processBlock(block));
    manager.prepareToPlay(96000.0);
    CHECK(manager.getState() == CalibrationState::Idle);
    CHECK_FALSE(manager.processBlock(block));
}
