#pragma once

#include <juce_core/juce_core.h>

struct CalibrationProfile
{
    juce::String name;
    float offsetDb = 0.0f;
    float calibrationFrequencyHz = 1000.0f;
    float calibrationLevelDbfs = -20.0f;
    float measuredSplDb = 0.0f;
    juce::String notes;

    juce::var toVar() const;
    static CalibrationProfile fromVar(const juce::var& v);
};
