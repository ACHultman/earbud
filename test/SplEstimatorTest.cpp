#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include "dsp/SplEstimator.h"
#include "TestHelpers.h"

using Catch::Matchers::WithinAbs;
using namespace testhelpers;

namespace
{
    /** Runs a steady sine through the estimator in 512-sample blocks. */
    void runSine(SplEstimator& estimator, double amplitude, double sampleRate, double seconds,
                 int numChannels = 1, int silentChannel = -1)
    {
        const int blockSize = 512;
        juce::int64 position = 0;

        for (int block = 0; block < static_cast<int>(seconds * sampleRate) / blockSize; ++block)
        {
            auto buffer = makeSine(1000.0, amplitude, sampleRate, blockSize, numChannels, position);
            if (silentChannel >= 0)
                buffer.clear(silentChannel, 0, blockSize);
            estimator.processBlock(buffer);
            position += blockSize;
        }
    }

    void runConstant(SplEstimator& estimator, float value, double sampleRate, double seconds, int blockSize = 480)
    {
        juce::AudioBuffer<float> buffer(1, blockSize);
        juce::FloatVectorOperations::fill(buffer.getWritePointer(0), value, blockSize);

        const auto total = static_cast<juce::int64>(std::llround(seconds * sampleRate));
        for (juce::int64 done = 0; done < total; done += blockSize)
        {
            const int n = static_cast<int>(std::min<juce::int64>(blockSize, total - done));
            juce::AudioBuffer<float> view(buffer.getArrayOfWritePointers(), 1, n);
            estimator.processBlock(view);
        }
    }
}

TEST_CASE("A full-scale sine reads -3.01 dBFS", "[spl]")
{
    for (double sampleRate : kSampleRates)
    {
        SplEstimator estimator;
        estimator.prepareToPlay(sampleRate, 512);
        runSine(estimator, 1.0, sampleRate, 2.0);
        INFO("sample rate " << sampleRate);
        CHECK_THAT(static_cast<double>(estimator.getCurrentRmsDbfs()), WithinAbs(-3.0103, 0.01));
    }
}

TEST_CASE("A sine at -20 dBFS peak reads -23.01 dBFS", "[spl]")
{
    SplEstimator estimator;
    estimator.prepareToPlay(48000.0, 512);
    runSine(estimator, 0.1, 48000.0, 2.0);
    CHECK_THAT(static_cast<double>(estimator.getCurrentRmsDbfs()), WithinAbs(-23.0103, 0.01));
}

TEST_CASE("The calibration offset is added to every level", "[spl]")
{
    SplEstimator estimator;
    estimator.prepareToPlay(48000.0, 512);
    estimator.setCalibrationOffset(117.0f);
    runSine(estimator, 0.1, 48000.0, 2.0);

    CHECK_THAT(static_cast<double>(estimator.getCurrentSpl()), WithinAbs(117.0 - 23.0103, 0.01));
    CHECK_THAT(static_cast<double>(estimator.getBlockLeqSpl()), WithinAbs(117.0 - 23.0103, 0.05));
    CHECK_THAT(static_cast<double>(estimator.getCurrentPeakSpl()), WithinAbs(117.0 - 20.0, 0.05));
}

TEST_CASE("A signal in one ear reads the same as the same signal in both", "[spl]")
{
    SplEstimator both, leftOnly, rightOnly;
    for (auto* e : { &both, &leftOnly, &rightOnly })
        e->prepareToPlay(48000.0, 512);

    runSine(both, 0.5, 48000.0, 2.0, 2);
    runSine(leftOnly, 0.5, 48000.0, 2.0, 2, 1);
    runSine(rightOnly, 0.5, 48000.0, 2.0, 2, 0);

    CHECK_THAT(static_cast<double>(both.getCurrentRmsDbfs()), WithinAbs(-9.0309, 0.01));
    CHECK_THAT(static_cast<double>(leftOnly.getCurrentRmsDbfs()), WithinAbs(-9.0309, 0.01));
    CHECK_THAT(static_cast<double>(rightOnly.getCurrentRmsDbfs()), WithinAbs(-9.0309, 0.01));
    CHECK_THAT(static_cast<double>(leftOnly.getBlockLeqDbfs()), WithinAbs(-9.0309, 0.05));
}

TEST_CASE("Fast and Slow follow the IEC 61672-1 exponential time weighting", "[spl]")
{
    struct Case { float tauMs; double decayDbPerSecond; };

    // Decay after the signal stops is 10 log10(e) / tau: 34.7 dB/s Fast, 4.3 dB/s Slow.
    for (const auto& c : { Case{ 125.0f, 34.74 }, Case{ 1000.0f, 4.343 } })
    {
        const double sampleRate = 48000.0;
        const double tau = static_cast<double>(c.tauMs) / 1000.0;
        INFO("time constant " << c.tauMs << " ms");

        // Onset: one time constant into a step, the level is 10 log10(1 - 1/e) = -1.99 dB.
        SplEstimator onset;
        onset.prepareToPlay(sampleRate, 480);
        onset.setIntegrationTimeMs(c.tauMs);
        runConstant(onset, 1.0f, sampleRate, tau);
        CHECK_THAT(static_cast<double>(onset.getCurrentRmsDbfs()), WithinAbs(-1.991, 0.01));

        // Decay: settle, then go silent for 0.5 s.
        SplEstimator decay;
        decay.prepareToPlay(sampleRate, 480);
        decay.setIntegrationTimeMs(c.tauMs);
        runConstant(decay, 1.0f, sampleRate, 20.0 * tau);
        CHECK_THAT(static_cast<double>(decay.getCurrentRmsDbfs()), WithinAbs(0.0, 0.001));
        runConstant(decay, 0.0f, sampleRate, 0.5);
        CHECK_THAT(static_cast<double>(decay.getCurrentRmsDbfs()), WithinAbs(-0.5 * c.decayDbPerSecond, 0.01));
    }
}

TEST_CASE("Slow weighting converges at 192 kHz", "[spl]")
{
    // The smoothing coefficient is 5e-6 here. A single-precision accumulator
    // stops moving about 0.025 dB short of the target.
    SplEstimator estimator;
    estimator.prepareToPlay(192000.0, 512);
    estimator.setIntegrationTimeMs(1000.0f);
    runConstant(estimator, 1.0f, 192000.0, 20.0, 512);
    CHECK_THAT(static_cast<double>(estimator.getCurrentRmsDbfs()), WithinAbs(0.0, 0.001));
}

TEST_CASE("The time-weighted level does not depend on block size", "[spl]")
{
    SplEstimator small, large;
    small.prepareToPlay(48000.0, 32);
    large.prepareToPlay(48000.0, 4096);
    runConstant(small, 0.25f, 48000.0, 0.3, 32);
    runConstant(large, 0.25f, 48000.0, 0.3, 4096);
    CHECK_THAT(static_cast<double>(small.getCurrentRmsDbfs()),
               WithinAbs(static_cast<double>(large.getCurrentRmsDbfs()), 1e-4));
}

TEST_CASE("Block Leq is the level of the block alone", "[spl]")
{
    SplEstimator estimator;
    estimator.prepareToPlay(48000.0, 4800);

    auto loud = makeSine(1000.0, 1.0, 48000.0, 4800);
    estimator.processBlock(loud);
    CHECK_THAT(static_cast<double>(estimator.getBlockLeqDbfs()), WithinAbs(-3.0103, 0.001));

    auto quiet = makeSine(1000.0, 0.01, 48000.0, 4800);
    estimator.processBlock(quiet);
    CHECK_THAT(static_cast<double>(estimator.getBlockLeqDbfs()), WithinAbs(-43.0103, 0.001));
}

TEST_CASE("Peak is the largest sample on any channel, held with a 20 dB/s decay", "[spl]")
{
    for (int blockSize : { 64, 4096 })
    {
        INFO("block size " << blockSize);
        SplEstimator estimator;
        estimator.prepareToPlay(48000.0, blockSize);

        juce::AudioBuffer<float> buffer(2, blockSize);
        buffer.clear();
        buffer.setSample(1, blockSize / 2, -0.5f);
        estimator.processBlock(buffer);
        CHECK_THAT(static_cast<double>(estimator.getCurrentPeakDbfs()), WithinAbs(-6.0206, 0.001));

        // One second of silence later the hold has fallen by 20 dB.
        buffer.clear();
        for (int done = 0; done < 48000; done += blockSize)
        {
            juce::AudioBuffer<float> view(buffer.getArrayOfWritePointers(), 2, std::min(blockSize, 48000 - done));
            estimator.processBlock(view);
        }
        CHECK_THAT(static_cast<double>(estimator.getCurrentPeakDbfs()), WithinAbs(-26.0206, 0.001));
    }
}

TEST_CASE("Silence reads the floor, and reset returns to it", "[spl]")
{
    SplEstimator estimator;
    estimator.prepareToPlay(48000.0, 512);

    juce::AudioBuffer<float> silence(2, 512);
    silence.clear();
    estimator.processBlock(silence);
    CHECK(estimator.getCurrentRmsDbfs() == SplEstimator::kSilenceDbfs);
    CHECK(estimator.getCurrentPeakDbfs() == SplEstimator::kSilenceDbfs);

    runSine(estimator, 1.0, 48000.0, 0.5);
    CHECK(estimator.getCurrentRmsDbfs() > -10.0f);
    estimator.reset();
    CHECK(estimator.getCurrentRmsDbfs() == SplEstimator::kSilenceDbfs);
    estimator.processBlock(silence);
    CHECK(estimator.getCurrentRmsDbfs() == SplEstimator::kSilenceDbfs);
}
