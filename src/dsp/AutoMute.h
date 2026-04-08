#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

class AutoMute
{
public:
    void prepareToPlay(double sampleRate, int blockSize);

    void setEnabled(bool enabled) { this->enabled = enabled; }
    void setThresholdSpl(float dba) { thresholdSpl = dba; }
    void setReleaseTimeMs(float ms);

    void processMute(juce::AudioBuffer<float>& buffer, float currentPeakSpl);
    bool isMuted() const { return muted; }

private:
    bool enabled = false;
    bool muted = false;
    float thresholdSpl = 110.0f;

    int muteSamplesRemaining = 0;
    int releaseTimeSamples = 0;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> muteGain;
    double currentSampleRate = 44100.0;
};
