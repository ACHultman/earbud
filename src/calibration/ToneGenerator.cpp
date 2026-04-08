#include "ToneGenerator.h"
#include <cmath>

void ToneGenerator::start(float frequencyHz, float amplitudeDbfs, double sampleRate, float durationSeconds)
{
    frequency = frequencyHz;
    amplitude = std::pow(10.0f, amplitudeDbfs / 20.0f);
    phase = 0.0;
    phaseIncrement = 2.0 * juce::MathConstants<double>::pi * static_cast<double>(frequencyHz) / sampleRate;
    remainingSamples = static_cast<int>(durationSeconds * static_cast<float>(sampleRate));
    active = true;
}

void ToneGenerator::stop()
{
    active = false;
    remainingSamples = 0;
}

void ToneGenerator::fillBuffer(juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if (!active)
        return;

    int samplesToWrite = std::min(numSamples, remainingSamples);

    for (int i = 0; i < samplesToWrite; ++i)
    {
        float sample = amplitude * static_cast<float>(std::sin(phase));
        phase += phaseIncrement;

        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.getWritePointer(ch)[startSample + i] += sample;
    }

    remainingSamples -= samplesToWrite;
    if (remainingSamples <= 0)
        active = false;
}
