#include "SplEstimator.h"
#include <cmath>

namespace
{
    float powerToDb(double meanSquare)
    {
        return meanSquare > 1e-10 ? static_cast<float>(10.0 * std::log10(meanSquare))
                                  : SplEstimator::kSilenceDbfs;
    }
}

void SplEstimator::prepareToPlay(double sampleRate, int /*blockSize*/)
{
    currentSampleRate = sampleRate;
    updateCoefficients();
    reset();
}

void SplEstimator::reset()
{
    for (auto& ms : meanSquare)
        ms = 0.0;

    peakHold = 0.0;
    rmsDbfs = blockLeqDbfs = peakDbfs = kSilenceDbfs;
}

void SplEstimator::setIntegrationTimeMs(float ms)
{
    if (juce::exactlyEqual(ms, integrationTimeMs))
        return;

    integrationTimeMs = ms;
    updateCoefficients();
}

void SplEstimator::updateCoefficients()
{
    if (currentSampleRate <= 0.0)
        return;

    // One-pole low-pass on the squared signal with time constant tau.
    const double tau = static_cast<double>(integrationTimeMs) / 1000.0;
    smoothingCoeff = 1.0 - std::exp(-1.0 / (tau * currentSampleRate));

    // Peak hold decays at 20 dB per second.
    peakDecayPerSample = std::pow(10.0, -20.0 / 20.0 / currentSampleRate);
}

void SplEstimator::processBlock(const juce::AudioBuffer<float>& buffer)
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = juce::jmin(buffer.getNumChannels(), kMaxChannels);

    if (numSamples == 0 || numChannels == 0)
        return;

    double loudestMeanSquare = 0.0;
    double loudestBlockMeanSquare = 0.0;
    double blockPeak = 0.0;

    for (int ch = 0; ch < numChannels; ++ch)
    {
        const float* data = buffer.getReadPointer(ch);
        double ms = meanSquare[ch];
        double sum = 0.0;

        for (int i = 0; i < numSamples; ++i)
        {
            const double x = static_cast<double>(data[i]);
            const double x2 = x * x;
            sum += x2;
            ms += smoothingCoeff * (x2 - ms);
            blockPeak = std::max(blockPeak, std::abs(x));
        }

        meanSquare[ch] = ms;
        loudestMeanSquare = std::max(loudestMeanSquare, ms);
        loudestBlockMeanSquare = std::max(loudestBlockMeanSquare, sum / static_cast<double>(numSamples));
    }

    // The hold decays over the block, then a higher peak in this block replaces it.
    peakHold *= std::pow(peakDecayPerSample, static_cast<double>(numSamples));
    peakHold = std::max(peakHold, blockPeak);

    rmsDbfs = powerToDb(loudestMeanSquare);
    blockLeqDbfs = powerToDb(loudestBlockMeanSquare);
    peakDbfs = powerToDb(peakHold * peakHold);
}
