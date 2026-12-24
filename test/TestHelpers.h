#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>

namespace testhelpers
{
    inline constexpr double kSampleRates[] = { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 };

    /** Fills every channel with the same sine. startSample keeps phase continuous across blocks. */
    inline juce::AudioBuffer<float> makeSine(double frequencyHz, double amplitude, double sampleRate,
                                             int numSamples, int numChannels = 1, juce::int64 startSample = 0)
    {
        juce::AudioBuffer<float> buffer(numChannels, numSamples);
        const double w = 2.0 * juce::MathConstants<double>::pi * frequencyHz / sampleRate;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = buffer.getWritePointer(ch);

            for (int i = 0; i < numSamples; ++i)
                data[i] = static_cast<float>(amplitude * std::sin(w * static_cast<double>(startSample + i)));
        }

        return buffer;
    }

    /** 10 log10 of the mean square of one channel over a sample range. */
    inline double levelDb(const juce::AudioBuffer<float>& buffer, int channel, int start, int length)
    {
        const float* data = buffer.getReadPointer(channel);
        double sum = 0.0;

        for (int i = start; i < start + length; ++i)
            sum += static_cast<double>(data[i]) * static_cast<double>(data[i]);

        return 10.0 * std::log10(sum / static_cast<double>(length) + 1e-30);
    }

    inline double levelDb(const juce::AudioBuffer<float>& buffer, int channel = 0)
    {
        return levelDb(buffer, channel, 0, buffer.getNumSamples());
    }
}
