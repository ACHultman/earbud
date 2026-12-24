#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <limits>
#include "dsp/AWeighting.h"
#include "TestHelpers.h"

using Catch::Matchers::WithinAbs;
using namespace testhelpers;

namespace
{
    constexpr double kInf = std::numeric_limits<double>::infinity();

    // IEC 61672-1:2002, Table 2: A-weighting rounded to 0.1 dB and the class 1
    // tolerance limits. The limits are for a complete sound level meter,
    // microphone included, so a digital filter alone should sit well inside.
    struct Row { double nominalHz; double aWeightingDb; double plus; double minus; };

    constexpr Row kIecTable[] = {
        {    10.0, -70.4, 3.5, kInf }, {  12.5, -63.4, 3.0, kInf }, {    16.0, -56.7, 2.5,  4.5 },
        {    20.0, -50.5, 2.5,  2.5 }, {  25.0, -44.7, 2.5,  2.0 }, {    31.5, -39.4, 2.0,  2.0 },
        {    40.0, -34.6, 1.5,  1.5 }, {  50.0, -30.2, 1.5,  1.5 }, {    63.0, -26.2, 1.5,  1.5 },
        {    80.0, -22.5, 1.5,  1.5 }, { 100.0, -19.1, 1.5,  1.5 }, {   125.0, -16.1, 1.5,  1.5 },
        {   160.0, -13.4, 1.5,  1.5 }, { 200.0, -10.9, 1.5,  1.5 }, {   250.0,  -8.6, 1.4,  1.4 },
        {   315.0,  -6.6, 1.4,  1.4 }, { 400.0,  -4.8, 1.4,  1.4 }, {   500.0,  -3.2, 1.4,  1.4 },
        {   630.0,  -1.9, 1.4,  1.4 }, { 800.0,  -0.8, 1.4,  1.4 }, {  1000.0,   0.0, 1.1,  1.1 },
        {  1250.0,   0.6, 1.4,  1.4 }, { 1600.0,  1.0, 1.6,  1.6 }, {  2000.0,   1.2, 1.6,  1.6 },
        {  2500.0,   1.3, 1.6,  1.6 }, { 3150.0,  1.2, 1.6,  1.6 }, {  4000.0,   1.0, 1.6,  1.6 },
        {  5000.0,   0.5, 2.1,  2.1 }, { 6300.0, -0.1, 2.1,  2.6 }, {  8000.0,  -1.1, 2.1,  3.1 },
        { 10000.0,  -2.5, 2.6,  3.6 }, { 12500.0, -4.3, 3.0, 6.0 }, { 16000.0,  -6.6, 3.5, 17.0 },
        { 20000.0,  -9.3, 4.0, kInf },
    };

    // The table's nominal frequencies stand for exact third-octave frequencies.
    double exactFrequency(int rowIndex) { return 1000.0 * std::pow(10.0, (rowIndex - 20) / 10.0); }

    /** Gain in dB of a steady sine through the filter, measured in the time domain. */
    double measuredGainDb(double frequencyHz, double sampleRate, int numChannels = 1)
    {
        AWeighting filter;
        filter.prepareToPlay(sampleRate, 512);

        // Two seconds of settling, then one second of measurement, in host-sized blocks.
        const int blockSize = 512;
        const auto settleBlocks = static_cast<int>(2.0 * sampleRate) / blockSize;
        const auto measureBlocks = static_cast<int>(sampleRate) / blockSize;
        juce::int64 position = 0;
        double inSum = 0.0, outSum = 0.0;

        for (int block = 0; block < settleBlocks + measureBlocks; ++block)
        {
            auto buffer = makeSine(frequencyHz, 0.5, sampleRate, blockSize, numChannels, position);
            const auto input = buffer;
            filter.processBlock(buffer);
            position += blockSize;

            if (block >= settleBlocks)
            {
                inSum += std::pow(10.0, levelDb(input, numChannels - 1) / 10.0);
                outSum += std::pow(10.0, levelDb(buffer, numChannels - 1) / 10.0);
            }
        }

        return 10.0 * std::log10(outSum / inSum);
    }
}

TEST_CASE("The reference curve reproduces the IEC 61672-1 table", "[aweighting]")
{
    for (int i = 0; i < static_cast<int>(std::size(kIecTable)); ++i)
    {
        INFO("nominal frequency " << kIecTable[i].nominalHz << " Hz");
        // The table is rounded to 0.1 dB.
        CHECK_THAT(AWeighting::referenceMagnitudeDb(exactFrequency(i)), WithinAbs(kIecTable[i].aWeightingDb, 0.06));
    }
}

TEST_CASE("A 1 kHz sine passes at 0 dB at every supported sample rate", "[aweighting]")
{
    for (double sampleRate : kSampleRates)
    {
        INFO("sample rate " << sampleRate);
        CHECK_THAT(measuredGainDb(1000.0, sampleRate), WithinAbs(0.0, 0.01));
    }
}

TEST_CASE("Sines at 100 Hz and 10 kHz are attenuated by the known amounts", "[aweighting]")
{
    // Analytic values: -19.14 dB at 100 Hz, -2.49 dB at 10 kHz.
    CHECK_THAT(measuredGainDb(100.0, 48000.0), WithinAbs(-19.14, 0.1));
    CHECK_THAT(measuredGainDb(100.0, 44100.0), WithinAbs(-19.14, 0.1));

    // The bilinear transform bends the response near Nyquist. At 96 kHz the
    // error at 10 kHz is small. At 48 kHz and 44.1 kHz it is larger but within class 1.
    CHECK_THAT(measuredGainDb(10000.0, 96000.0), WithinAbs(-2.49, 0.2));
    CHECK_THAT(measuredGainDb(10000.0, 48000.0), WithinAbs(-2.49, 0.75));
    CHECK_THAT(measuredGainDb(10000.0, 44100.0), WithinAbs(-2.49, 0.8));
}

TEST_CASE("The filter stays inside IEC 61672-1 class 1 limits at every sample rate", "[aweighting]")
{
    for (double sampleRate : kSampleRates)
    {
        AWeighting filter;
        filter.prepareToPlay(sampleRate, 512);

        for (int i = 0; i < static_cast<int>(std::size(kIecTable)); ++i)
        {
            const double f = exactFrequency(i);
            const double error = filter.getMagnitudeDb(f) - AWeighting::referenceMagnitudeDb(f);
            INFO("sample rate " << sampleRate << ", " << kIecTable[i].nominalHz << " Hz, error " << error << " dB");

            CHECK(error <= kIecTable[i].plus);
            CHECK(error >= -kIecTable[i].minus);

            // Tighter limits than the standard, to catch regressions:
            // 0.9 dB up to 10 kHz at the 44.1/48 kHz rates, 0.2 dB at the higher rates.
            if (f >= 15.0 && f <= 10500.0)
                CHECK(std::abs(error) <= (sampleRate < 50000.0 ? 0.9 : 0.2));
        }
    }
}

TEST_CASE("The processed audio matches the stated magnitude response", "[aweighting]")
{
    // Checks the sample loop against getMagnitudeDb(), including the 20.6 Hz
    // double pole at 192 kHz, which is where single precision falls apart.
    struct Case { double frequencyHz; double sampleRate; };

    for (const auto& c : { Case{ 31.5, 192000.0 }, Case{ 31.5, 44100.0 }, Case{ 250.0, 96000.0 },
                           Case{ 4000.0, 44100.0 }, Case{ 16000.0, 48000.0 } })
    {
        AWeighting filter;
        filter.prepareToPlay(c.sampleRate, 512);
        INFO(c.frequencyHz << " Hz at " << c.sampleRate << " Hz");
        CHECK_THAT(measuredGainDb(c.frequencyHz, c.sampleRate), WithinAbs(filter.getMagnitudeDb(c.frequencyHz), 0.02));
    }
}

TEST_CASE("Both channels are filtered, each with its own state", "[aweighting]")
{
    CHECK_THAT(measuredGainDb(100.0, 48000.0, 2), WithinAbs(-19.14, 0.1));

    AWeighting filter;
    filter.prepareToPlay(48000.0, 512);

    auto buffer = makeSine(1000.0, 0.5, 48000.0, 4800, 2);
    buffer.clear(1, 0, buffer.getNumSamples());
    filter.processBlock(buffer);

    CHECK(buffer.getMagnitude(0, 0, buffer.getNumSamples()) > 0.4f);
    CHECK(buffer.getMagnitude(1, 0, buffer.getNumSamples()) == 0.0f);
}

TEST_CASE("reset and prepareToPlay clear the filter state", "[aweighting]")
{
    AWeighting filter;
    filter.prepareToPlay(48000.0, 512);

    auto loud = makeSine(50.0, 1.0, 48000.0, 4800);
    filter.processBlock(loud);

    juce::AudioBuffer<float> silence(1, 512);

    filter.reset();
    silence.clear();
    filter.processBlock(silence);
    CHECK(silence.getMagnitude(0, 0, 512) == 0.0f);

    filter.processBlock(loud);
    filter.prepareToPlay(96000.0, 512);
    silence.clear();
    filter.processBlock(silence);
    CHECK(silence.getMagnitude(0, 0, 512) == 0.0f);
}
