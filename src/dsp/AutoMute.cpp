#include "AutoMute.h"

void AutoMute::prepareToPlay(double sampleRate, int /*blockSize*/)
{
    currentSampleRate = sampleRate;
    muteGain.reset(sampleRate, kRampSeconds);
    setReleaseTimeMs(2000.0f);
    reset();
}

void AutoMute::reset()
{
    muted = false;
    muteSamplesRemaining = 0;
    muteGain.setCurrentAndTargetValue(1.0f);
}

void AutoMute::setReleaseTimeMs(float ms)
{
    releaseTimeSamples = static_cast<int>(static_cast<double>(ms) / 1000.0 * currentSampleRate);
}

void AutoMute::processMute(juce::AudioBuffer<float>& buffer, float currentPeakSpl)
{
    const int numSamples = buffer.getNumSamples();

    if (! enabled)
    {
        if (muted)
        {
            muted = false;
            muteSamplesRemaining = 0;
            muteGain.setTargetValue(1.0f);
        }
    }
    else if (currentPeakSpl > thresholdSpl)
    {
        muted = true;
        muteSamplesRemaining = releaseTimeSamples;
        muteGain.setTargetValue(0.0f);
    }
    else if (muted)
    {
        muteSamplesRemaining -= numSamples;

        if (muteSamplesRemaining <= 0)
        {
            muted = false;
            muteGain.setTargetValue(1.0f);
        }
    }

    // Unity gain and not ramping: leave the audio untouched.
    if (! muteGain.isSmoothing() && juce::exactlyEqual(muteGain.getTargetValue(), 1.0f))
        return;

    float* const* channels = buffer.getArrayOfWritePointers();
    const int numChannels = buffer.getNumChannels();

    for (int i = 0; i < numSamples; ++i)
    {
        const float gain = muteGain.getNextValue();

        for (int ch = 0; ch < numChannels; ++ch)
            channels[ch][i] *= gain;
    }
}
