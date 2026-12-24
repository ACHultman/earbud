#pragma once

#include <juce_core/juce_core.h>

struct CalibrationProfile
{
    juce::String name;

    /** dB SPL that corresponds to 0 dBFS on the meter's scale (mean square of 1.0). */
    float offsetDb = 0.0f;
    float calibrationFrequencyHz = 1000.0f;
    float calibrationLevelDbfs = -20.0f;    // peak level of the tone that was played
    float measuredSplDb = 0.0f;
    juce::String notes;
    bool calibrated = false;

    juce::var toVar() const;
    static CalibrationProfile fromVar(const juce::var& v);
};
