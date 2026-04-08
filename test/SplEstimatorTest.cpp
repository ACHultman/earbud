#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <juce_audio_basics/juce_audio_basics.h>
#include "dsp/SplEstimator.h"
#include <cmath>

using Catch::Matchers::WithinAbs;

namespace
{
    juce::AudioBuffer<float> generateSine(float amplitude, double sampleRate, int numSamples)
    {
        juce::AudioBuffer<float> buffer(1, numSamples);
        float* data = buffer.getWritePointer(0);
        double phase = 0.0;
        double phaseInc = 2.0 * juce::MathConstants<double>::pi * 1000.0 / sampleRate;

        for (int i = 0; i < numSamples; ++i)
        {
            data[i] = amplitude * static_cast<float>(std::sin(phase));
            phase += phaseInc;
        }
        return buffer;
    }
}

TEST_CASE("SplEstimator measures correct dBFS for known amplitude", "[spl]")
{
    const double sampleRate = 48000.0;
    const int blockSize = 4800;  // 100ms

    SplEstimator estimator;
    estimator.prepareToPlay(sampleRate, blockSize);
    estimator.setIntegrationTimeMs(125.0f);

    // Full-scale sine: amplitude = 1.0, RMS = 1/sqrt(2) = 0.707, dBFS = -3.01
    auto buffer = generateSine(1.0f, sampleRate, blockSize);

    // Process several blocks to let the EMA converge
    for (int i = 0; i < 20; ++i)
    {
        buffer = generateSine(1.0f, sampleRate, blockSize);
        estimator.processBlock(buffer);
    }

    float rmsDbfs = estimator.getCurrentRmsDbfs();

    // Full-scale sine RMS is -3.01 dBFS
    REQUIRE_THAT(static_cast<double>(rmsDbfs), WithinAbs(-3.01, 1.0));
}

TEST_CASE("SplEstimator applies calibration offset correctly", "[spl]")
{
    const double sampleRate = 48000.0;
    const int blockSize = 4800;

    SplEstimator estimator;
    estimator.prepareToPlay(sampleRate, blockSize);
    estimator.setCalibrationOffset(94.0f);  // Common calibration: 94 dB SPL = 0 dBFS

    auto buffer = generateSine(1.0f, sampleRate, blockSize);
    for (int i = 0; i < 20; ++i)
    {
        buffer = generateSine(1.0f, sampleRate, blockSize);
        estimator.processBlock(buffer);
    }

    float splDba = estimator.getCurrentSplDba();
    float expectedSpl = estimator.getCurrentRmsDbfs() + 94.0f;

    REQUIRE_THAT(static_cast<double>(splDba), WithinAbs(static_cast<double>(expectedSpl), 0.01));
}

TEST_CASE("SplEstimator reads silence as very low level", "[spl]")
{
    const double sampleRate = 48000.0;
    const int blockSize = 4800;

    SplEstimator estimator;
    estimator.prepareToPlay(sampleRate, blockSize);

    juce::AudioBuffer<float> silence(1, blockSize);
    silence.clear();

    for (int i = 0; i < 10; ++i)
        estimator.processBlock(silence);

    REQUIRE(estimator.getCurrentRmsDbfs() < -90.0f);
}
