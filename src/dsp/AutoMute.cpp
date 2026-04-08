#include "AutoMute.h"

void AutoMute::prepareToPlay(double sampleRate, int /*blockSize*/)
{
    currentSampleRate = sampleRate;
    muteGain.reset(sampleRate, 0.005);  // 5ms ramp
    muteGain.setCurrentAndTargetValue(1.0f);
    setReleaseTimeMs(2000.0f);
}

void AutoMute::setReleaseTimeMs(float ms)
{
    releaseTimeSamples = static_cast<int>(ms / 1000.0 * currentSampleRate);
}

void AutoMute::processMute(juce::AudioBuffer<float>& buffer, float currentPeakSpl)
{
    if (!enabled)
    {
        if (muted)
        {
            muteGain.setTargetValue(1.0f);
            muted = false;
            muteSamplesRemaining = 0;
        }
        // Apply any remaining smoothing
        if (muteGain.isSmoothing())
        {
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                float gain = muteGain.getNextValue();
                for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                    buffer.getWritePointer(ch)[i] *= gain;
            }
        }
        return;
    }

    // Check if we should trigger mute
    if (currentPeakSpl > thresholdSpl)
    {
        muted = true;
        muteSamplesRemaining = releaseTimeSamples;
        muteGain.setTargetValue(0.0f);
    }

    // Count down release
    if (muted && muteSamplesRemaining > 0)
    {
        muteSamplesRemaining -= buffer.getNumSamples();
        if (muteSamplesRemaining <= 0)
        {
            muted = false;
            muteGain.setTargetValue(1.0f);
        }
    }

    // Apply gain (smoothed to avoid clicks)
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        float gain = muteGain.getNextValue();
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.getWritePointer(ch)[i] *= gain;
    }
}
