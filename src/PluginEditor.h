#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "gui/SplMeter.h"
#include "gui/ExposureMeter.h"
#include "gui/CalibrationPanel.h"
#include "gui/WarningOverlay.h"
#include "gui/LookAndFeel.h"

class EarbudEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit EarbudEditor(EarbudProcessor&);
    ~EarbudEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    EarbudProcessor& earbud;

    EarbudLookAndFeel lookAndFeel;

    SplMeter splMeter;
    ExposureMeter exposureMeter;
    CalibrationPanel calibrationPanel;
    WarningOverlay warningOverlay;

    juce::Label titleLabel;
    juce::Label splReadout;
    juce::Label peakReadout;
    juce::Label leqReadout;
    juce::Label doseLabel;
    juce::Label timeRemainingLabel;
    juce::Label sessionTimeLabel;

    juce::ToggleButton autoMuteToggle{"Auto-Mute"};
    juce::Slider autoMuteThresholdSlider;
    juce::Label autoMuteThresholdLabel;

    juce::TextButton resetSessionButton{"Reset Session"};

    int dividerYs[4] = {};

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoMuteAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> thresholdAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EarbudEditor)
};
