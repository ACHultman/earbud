#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

class ToneGenerator
{
public:
    void start(float frequencyHz, float amplitudeDbfs, double sampleRate, float durationSeconds);
    void stop();
    bool isPlaying() const { return active; }

    void fillBuffer(juce::AudioBuffer<float>& buffer, int startSample, int numSamples);

private:
    float frequency = 1000.0f;
    float amplitude = 0.1f;  // linear
    double phase = 0.0;
    double phaseIncrement = 0.0;
    int remainingSamples = 0;
    bool active = false;
};
