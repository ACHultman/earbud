#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include "dsp/AutoMute.h"
#include "TestHelpers.h"

using Catch::Matchers::WithinAbs;

namespace
{
    juce::AudioBuffer<float> makeConstant(float value, int numSamples)
    {
        juce::AudioBuffer<float> buffer(2, numSamples);
        for (int ch = 0; ch < 2; ++ch)
            juce::FloatVectorOperations::fill(buffer.getWritePointer(ch), value, numSamples);
        return buffer;
    }
}

TEST_CASE("AutoMute leaves audio bit-exact when disabled or below threshold", "[automute]")
{
    AutoMute mute;
    mute.prepareToPlay(48000.0, 512);

    const auto original = testhelpers::makeSine(997.0, 0.5, 48000.0, 512, 2);

    auto buffer = original;
    mute.setEnabled(false);
    mute.processMute(buffer, 120.0f);
    CHECK_FALSE(mute.isMuted());
    CHECK(std::equal(buffer.getReadPointer(0), buffer.getReadPointer(0) + 512, original.getReadPointer(0)));

    buffer = original;
    mute.setEnabled(true);
    mute.setThresholdSpl(100.0f);
    mute.processMute(buffer, 99.9f);
    CHECK_FALSE(mute.isMuted());
    CHECK(std::equal(buffer.getReadPointer(1), buffer.getReadPointer(1) + 512, original.getReadPointer(1)));
}

TEST_CASE("AutoMute ramps to silence in 5 ms without a step", "[automute]")
{
    for (double sampleRate : { 44100.0, 96000.0 })
    {
        AutoMute mute;
        mute.prepareToPlay(sampleRate, 512);
        mute.setEnabled(true);
        mute.setThresholdSpl(100.0f);

        const int numSamples = static_cast<int>(sampleRate * 0.02);
        auto buffer = makeConstant(1.0f, numSamples);
        mute.processMute(buffer, 100.5f);
        REQUIRE(mute.isMuted());

        const float* gain = buffer.getReadPointer(0);
        const int rampSamples = static_cast<int>(std::floor(AutoMute::kRampSeconds * sampleRate));
        const float maxStep = 1.0f / static_cast<float>(rampSamples) + 1e-6f;

        CHECK(gain[0] < 1.0f);
        for (int i = 1; i < numSamples; ++i)
        {
            REQUIRE(gain[i] <= gain[i - 1]);
            REQUIRE(gain[i - 1] - gain[i] <= maxStep);
        }

        CHECK(gain[rampSamples] == 0.0f);
        CHECK(gain[numSamples - 1] == 0.0f);
        CHECK(std::equal(gain, gain + numSamples, buffer.getReadPointer(1)));
    }
}

TEST_CASE("AutoMute holds for the release time after the level drops, then ramps back", "[automute]")
{
    AutoMute mute;
    mute.prepareToPlay(48000.0, 480);
    mute.setEnabled(true);
    mute.setThresholdSpl(100.0f);
    mute.setReleaseTimeMs(100.0f);     // 4800 samples

    auto buffer = makeConstant(1.0f, 480);
    mute.processMute(buffer, 110.0f);
    REQUIRE(mute.isMuted());

    // Still over the threshold: the hold does not start counting.
    for (int i = 0; i < 20; ++i)
    {
        buffer = makeConstant(1.0f, 480);
        mute.processMute(buffer, 110.0f);
    }
    CHECK(mute.isMuted());
    CHECK(buffer.getMagnitude(0, 480) == 0.0f);

    // Below the threshold: muted for nine more blocks, released on the tenth.
    for (int i = 0; i < 9; ++i)
    {
        buffer = makeConstant(1.0f, 480);
        mute.processMute(buffer, 80.0f);
        REQUIRE(mute.isMuted());
        REQUIRE(buffer.getMagnitude(0, 480) == 0.0f);
    }

    buffer = makeConstant(1.0f, 480);
    mute.processMute(buffer, 80.0f);
    CHECK_FALSE(mute.isMuted());

    // The gain comes back as a ramp, not a step.
    const float* gain = buffer.getReadPointer(0);
    CHECK(gain[0] < 0.01f);
    CHECK_THAT(static_cast<double>(gain[479]), WithinAbs(1.0, 1e-6));
    for (int i = 1; i < 480; ++i)
        REQUIRE(gain[i] - gain[i - 1] <= 1.0f / 240.0f + 1e-6f);
}

TEST_CASE("Disabling AutoMute while muted ramps back up", "[automute]")
{
    AutoMute mute;
    mute.prepareToPlay(48000.0, 480);
    mute.setEnabled(true);
    mute.setThresholdSpl(100.0f);

    auto buffer = makeConstant(1.0f, 480);
    mute.processMute(buffer, 110.0f);
    REQUIRE(mute.isMuted());

    mute.setEnabled(false);
    buffer = makeConstant(1.0f, 480);
    mute.processMute(buffer, 110.0f);
    CHECK_FALSE(mute.isMuted());
    CHECK(buffer.getSample(0, 0) < 0.01f);
    CHECK_THAT(static_cast<double>(buffer.getSample(0, 479)), WithinAbs(1.0, 1e-6));
}

TEST_CASE("AutoMute reset returns to unity gain", "[automute]")
{
    AutoMute mute;
    mute.prepareToPlay(48000.0, 480);
    mute.setEnabled(true);
    mute.setThresholdSpl(100.0f);

    auto buffer = makeConstant(1.0f, 480);
    mute.processMute(buffer, 110.0f);
    REQUIRE(mute.isMuted());

    mute.reset();
    CHECK_FALSE(mute.isMuted());
    buffer = makeConstant(1.0f, 480);
    mute.processMute(buffer, 80.0f);
    CHECK(buffer.getMagnitude(0, 480) == 1.0f);
    CHECK(buffer.getSample(0, 0) == 1.0f);
}
