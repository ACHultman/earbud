#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class ExposureMeter : public juce::Component
{
public:
    void setDosePercent(float percent);
    void paint(juce::Graphics& g) override;

private:
    float dosePercent = 0.0f;
};
