#include <catch2/catch_test_macros.hpp>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "dsp/AutoMute.h"
#include <cmath>

namespace
{
    juce::AudioBuffer<float> makeSineBuffer(float amplitude, int numSamples)
    {
        juce::AudioBuffer<float> buffer(2, numSamples);
        for (int ch = 0; ch < 2; ++ch)
        {
            float* data = buffer.getWritePointer(ch);
            for (int i = 0; i < numSamples; ++i)
                data[i] = amplitude * std::sin(static_cast<float>(i) * 0.1f);
        }
        return buffer;
    }

    float getMaxAbsValue(const juce::AudioBuffer<float>& buffer)
    {
        float maxVal = 0.0f;
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            const float* data = buffer.getReadPointer(ch);
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                maxVal = std::max(maxVal, std::abs(data[i]));
        }
        return maxVal;
    }
}

TEST_CASE("AutoMute passes audio when disabled", "[automute]")
{
    AutoMute mute;
    mute.prepareToPlay(48000.0, 512);
    mute.setEnabled(false);

    auto buffer = makeSineBuffer(0.5f, 512);
    float originalMax = getMaxAbsValue(buffer);

    mute.processMute(buffer, 120.0f);  // Even with high SPL, should pass through

    REQUIRE(getMaxAbsValue(buffer) > 0.4f);
    REQUIRE_FALSE(mute.isMuted());
}

TEST_CASE("AutoMute mutes when threshold exceeded", "[automute]")
{
    AutoMute mute;
    mute.prepareToPlay(48000.0, 512);
    mute.setEnabled(true);
    mute.setThresholdSpl(100.0f);

    // Process several blocks with high SPL to allow smoothing to converge
    for (int i = 0; i < 20; ++i)
    {
        auto buffer = makeSineBuffer(0.5f, 512);
        mute.processMute(buffer, 110.0f);  // Above threshold
    }

    REQUIRE(mute.isMuted());

    // After muting, output should be near zero
    auto buffer = makeSineBuffer(0.5f, 512);
    mute.processMute(buffer, 110.0f);
    REQUIRE(getMaxAbsValue(buffer) < 0.01f);
}

TEST_CASE("AutoMute releases after release time", "[automute]")
{
    AutoMute mute;
    mute.prepareToPlay(48000.0, 512);
    mute.setEnabled(true);
    mute.setThresholdSpl(100.0f);
    mute.setReleaseTimeMs(100.0f);  // Short release for testing

    // Trigger mute
    auto buffer = makeSineBuffer(0.5f, 512);
    mute.processMute(buffer, 110.0f);
    REQUIRE(mute.isMuted());

    // Process enough blocks to exceed release time (100ms at 48kHz = 4800 samples)
    for (int i = 0; i < 20; ++i)  // 20 * 512 = 10240 samples > 4800
    {
        buffer = makeSineBuffer(0.5f, 512);
        mute.processMute(buffer, 80.0f);  // Below threshold now
    }

    REQUIRE_FALSE(mute.isMuted());
}
