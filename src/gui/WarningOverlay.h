#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class WarningOverlay : public juce::Component, private juce::Timer
{
public:
    WarningOverlay();

    void setWarningText(const juce::String& text);

    void paint(juce::Graphics& g) override;

private:
    void timerCallback() override;

    juce::String warningText;
    float alpha = 0.0f;
    bool pulsing = false;
    float pulsePhase = 0.0f;
};
