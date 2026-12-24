#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

/**
    Mutes the output for a hold time after the peak level crosses a threshold.

    This is a mute, not a limiter. There is no look-ahead. The decision is made
    once per processMute() call and the gain then ramps to zero over 5 ms, so
    the transient that triggers the mute is partly passed to the output.

    Not thread safe. No allocation anywhere.
*/
class AutoMute
{
public:
    static constexpr double kRampSeconds = 0.005;

    void prepareToPlay(double sampleRate, int blockSize);
    void reset();

    void setEnabled(bool shouldBeEnabled) { enabled = shouldBeEnabled; }
    void setThresholdSpl(float db) { thresholdSpl = db; }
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
