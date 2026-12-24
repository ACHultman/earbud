#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class EarbudProcessor;

class CalibrationPanel : public juce::Component, private juce::Timer
{
public:
    explicit CalibrationPanel(EarbudProcessor& processor);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void startCalibration();
    void finishCalibration();
    void hideSplInput();
    void refreshProfileLabel();

    EarbudProcessor& processor;

    juce::TextButton calibrateButton{"Calibrate"};
    juce::TextButton cancelButton{"Cancel"};
    juce::Label statusLabel;
    juce::Label profileLabel;
    juce::TextEditor splInputField;
    juce::TextButton applySplButton{"Apply"};
    juce::TextEditor profileNameField;

    bool awaitingSplInput = false;
    bool awaitingTone = false;
};
