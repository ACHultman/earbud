#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>

class AWeighting
{
public:
    void prepareToPlay(double sampleRate, int blockSize);
    void processBlock(juce::AudioBuffer<float>& buffer);
    void reset();

private:
    void computeCoefficients(double sampleRate);

    // A-weighting is implemented as a cascade of 4 second-order IIR sections
    // derived from the analog prototype via bilinear transform
    static constexpr int kNumStages = 4;
    juce::dsp::IIR::Filter<float> stages[kNumStages];
    // For stereo: duplicate filter per channel
    juce::dsp::IIR::Filter<float> stagesR[kNumStages];

    double currentSampleRate = 0.0;
    bool prepared = false;
};
