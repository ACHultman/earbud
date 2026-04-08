#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class SplMeter : public juce::Component
{
public:
    SplMeter();

    void setLevel(float levelDb);
    void setCalibrated(bool calibrated) { isCalibrated = calibrated; }

    void paint(juce::Graphics& g) override;

private:
    float currentLevel = -100.0f;
    float peakLevel = -100.0f;
    bool isCalibrated = false;

    // Map dB level to 0..1 range for the meter
    float levelToNormalized(float db) const;
};
