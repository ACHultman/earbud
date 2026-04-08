#include "SplEstimator.h"
#include <cmath>

void SplEstimator::prepareToPlay(double sampleRate, int /*blockSize*/)
{
    currentSampleRate = sampleRate;
    rmsSquaredSmoothed = 0.0f;
    peakHold = 0.0f;
    setIntegrationTimeMs(integrationTimeMs);
}

void SplEstimator::setIntegrationTimeMs(float ms)
{
    integrationTimeMs = ms;
    if (currentSampleRate > 0.0)
    {
        // Time constant for exponential moving average
        // alpha = 1 - exp(-1 / (tau * fs)) where tau = ms/1000
        double tau = static_cast<double>(ms) / 1000.0;
        smoothingCoeff = static_cast<float>(1.0 - std::exp(-1.0 / (tau * currentSampleRate)));

        // Peak decay: -20 dB/s
        peakDecayRate = static_cast<float>(std::pow(10.0, -20.0 / 20.0 / currentSampleRate));
    }
}

void SplEstimator::processBlock(const juce::AudioBuffer<float>& buffer)
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (numSamples == 0 || numChannels == 0)
        return;

    for (int i = 0; i < numSamples; ++i)
    {
        // Sum squared samples across channels
        float sumSquared = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            float sample = buffer.getSample(ch, i);
            sumSquared += sample * sample;
        }
        float meanSquared = sumSquared / static_cast<float>(numChannels);

        // Exponential moving average of squared signal
        rmsSquaredSmoothed += smoothingCoeff * (meanSquared - rmsSquaredSmoothed);

        // Peak tracking with decay
        float absSample = std::sqrt(meanSquared);
        if (absSample > peakHold)
            peakHold = absSample;
        else
            peakHold *= peakDecayRate;
    }

    // Convert to dBFS
    float rmsLinear = std::sqrt(rmsSquaredSmoothed);
    rmsDbfs = (rmsLinear > 1e-10f) ? 20.0f * std::log10(rmsLinear) : -100.0f;
    peakDbfs = (peakHold > 1e-10f) ? 20.0f * std::log10(peakHold) : -100.0f;
}
