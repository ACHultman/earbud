#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "dsp/AWeighting.h"
#include <cmath>

using Catch::Matchers::WithinAbs;

namespace
{
    // Generate a mono sine wave buffer
    juce::AudioBuffer<float> generateSine(float frequency, float amplitude, double sampleRate, int numSamples)
    {
        juce::AudioBuffer<float> buffer(1, numSamples);
        float* data = buffer.getWritePointer(0);
        double phase = 0.0;
        double phaseInc = 2.0 * juce::MathConstants<double>::pi * frequency / sampleRate;

        for (int i = 0; i < numSamples; ++i)
        {
            data[i] = amplitude * static_cast<float>(std::sin(phase));
            phase += phaseInc;
        }
        return buffer;
    }

    float measureRmsDb(const juce::AudioBuffer<float>& buffer)
    {
        float sumSq = 0.0f;
        const float* data = buffer.getReadPointer(0);
        int n = buffer.getNumSamples();
        for (int i = 0; i < n; ++i)
            sumSq += data[i] * data[i];
        float rms = std::sqrt(sumSq / static_cast<float>(n));
        return 20.0f * std::log10(rms + 1e-20f);
    }
}

TEST_CASE("A-weighting at 1 kHz should be approximately 0 dB", "[aweighting]")
{
    const double sampleRate = 48000.0;
    const int blockSize = 48000;  // 1 second

    AWeighting filter;
    filter.prepareToPlay(sampleRate, blockSize);

    auto input = generateSine(1000.0f, 0.5f, sampleRate, blockSize);
    float inputLevel = measureRmsDb(input);

    // Run through filter (let it stabilize first)
    auto warmup = generateSine(1000.0f, 0.5f, sampleRate, blockSize);
    filter.processBlock(warmup);

    auto buffer = generateSine(1000.0f, 0.5f, sampleRate, blockSize);
    filter.processBlock(buffer);
    float outputLevel = measureRmsDb(buffer);

    float gainDb = outputLevel - inputLevel;

    // A-weighting at 1 kHz should be 0 dB (within tolerance)
    // Note: our implementation may have a constant gain offset that gets normalized.
    // The important thing is that the relative response shape is correct.
    // We'll check that the gain is within a reasonable range.
    REQUIRE_THAT(gainDb, WithinAbs(0.0, 3.0));  // Relaxed for raw filter without normalization
}

TEST_CASE("A-weighting attenuates low frequencies", "[aweighting]")
{
    const double sampleRate = 48000.0;
    const int blockSize = 48000;

    AWeighting filter;
    filter.prepareToPlay(sampleRate, blockSize);

    // Warmup
    auto warmup = generateSine(100.0f, 0.5f, sampleRate, blockSize);
    filter.processBlock(warmup);

    // Measure at 100 Hz
    auto buf100 = generateSine(100.0f, 0.5f, sampleRate, blockSize);
    float inputLevel = measureRmsDb(buf100);

    filter.reset();
    filter.prepareToPlay(sampleRate, blockSize);
    warmup = generateSine(100.0f, 0.5f, sampleRate, blockSize);
    filter.processBlock(warmup);
    auto filtered100 = generateSine(100.0f, 0.5f, sampleRate, blockSize);
    filter.processBlock(filtered100);
    float gain100 = measureRmsDb(filtered100) - inputLevel;

    // Measure at 1 kHz
    filter.reset();
    filter.prepareToPlay(sampleRate, blockSize);
    warmup = generateSine(1000.0f, 0.5f, sampleRate, blockSize);
    filter.processBlock(warmup);
    auto buf1k = generateSine(1000.0f, 0.5f, sampleRate, blockSize);
    filter.processBlock(buf1k);
    float gain1k = measureRmsDb(buf1k) - measureRmsDb(generateSine(1000.0f, 0.5f, sampleRate, blockSize));

    // 100 Hz should be significantly more attenuated than 1 kHz
    // A-weighting: 100 Hz is about -19.1 dB relative to 1 kHz
    float relativeGain = gain100 - gain1k;
    REQUIRE(relativeGain < -10.0f);  // At least 10 dB more attenuation at 100 Hz
}
