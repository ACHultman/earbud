#include "PluginEditor.h"

EarbudEditor::EarbudEditor(EarbudProcessor& p)
    : AudioProcessorEditor(&p),
      earbud(p),
      calibrationPanel(p)
{
    setLookAndFeel(&lookAndFeel);
    setSize(400, 620);

    // Title
    titleLabel.setText("EARBUD", juce::dontSendNotification);
    titleLabel.setFont(juce::FontOptions(24.0f, juce::Font::bold));
    titleLabel.setJustificationType(juce::Justification::centred);
    titleLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(titleLabel);

    // SPL readouts
    splReadout.setFont(juce::FontOptions(32.0f, juce::Font::bold));
    splReadout.setJustificationType(juce::Justification::centredLeft);
    splReadout.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(splReadout);

    peakReadout.setFont(juce::FontOptions(14.0f));
    peakReadout.setJustificationType(juce::Justification::centredLeft);
    peakReadout.setColour(juce::Label::textColourId, juce::Colour(0xffaaaaaa));
    addAndMakeVisible(peakReadout);

    leqReadout.setFont(juce::FontOptions(14.0f));
    leqReadout.setJustificationType(juce::Justification::centredLeft);
    leqReadout.setColour(juce::Label::textColourId, juce::Colour(0xffaaaaaa));
    addAndMakeVisible(leqReadout);

    // Meters
    addAndMakeVisible(splMeter);
    addAndMakeVisible(exposureMeter);

    // Dose / time labels
    for (auto* label : {&doseLabel, &timeRemainingLabel, &sessionTimeLabel})
    {
        label->setFont(juce::FontOptions(13.0f));
        label->setColour(juce::Label::textColourId, juce::Colour(0xffcccccc));
        addAndMakeVisible(label);
    }

    // Calibration panel
    addAndMakeVisible(calibrationPanel);

    // Auto-mute controls
    addAndMakeVisible(autoMuteToggle);
    autoMuteAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        earbud.apvts, "autoMuteEnabled", autoMuteToggle);

    autoMuteThresholdSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    autoMuteThresholdSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
    autoMuteThresholdSlider.setTextValueSuffix(" dB peak");
    addAndMakeVisible(autoMuteThresholdSlider);
    thresholdAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        earbud.apvts, "autoMuteThreshold", autoMuteThresholdSlider);

    autoMuteThresholdLabel.setText("Mute Threshold:", juce::dontSendNotification);
    autoMuteThresholdLabel.setFont(juce::FontOptions(12.0f));
    autoMuteThresholdLabel.setColour(juce::Label::textColourId, juce::Colour(0xffaaaaaa));
    addAndMakeVisible(autoMuteThresholdLabel);

    // Reset button
    resetSessionButton.onClick = [this]() { earbud.resetExposureSession(); };
    addAndMakeVisible(resetSessionButton);

    // Warning overlay on top
    addAndMakeVisible(warningOverlay);
    warningOverlay.setAlwaysOnTop(true);

    startTimerHz(30);
}

EarbudEditor::~EarbudEditor()
{
    setLookAndFeel(nullptr);
}

void EarbudEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff1e1e2e));

    // Section dividers
    g.setColour(juce::Colour(0xff333344));
    const float right = static_cast<float>(getWidth()) - 10.0f;
    g.drawHorizontalLine(50, 10.0f, right);
    g.drawHorizontalLine(310, 10.0f, right);
    g.drawHorizontalLine(410, 10.0f, right);
    g.drawHorizontalLine(510, 10.0f, right);
}

void EarbudEditor::resized()
{
    auto area = getLocalBounds().reduced(15);

    // Title
    titleLabel.setBounds(area.removeFromTop(40));
    area.removeFromTop(15);

    // SPL meter section
    auto meterSection = area.removeFromTop(245);
    splMeter.setBounds(meterSection.removeFromLeft(60));
    meterSection.removeFromLeft(15);

    auto readoutArea = meterSection;
    splReadout.setBounds(readoutArea.removeFromTop(45));
    peakReadout.setBounds(readoutArea.removeFromTop(25));
    leqReadout.setBounds(readoutArea.removeFromTop(25));

    area.removeFromTop(15);

    // Exposure section
    auto exposureSection = area.removeFromTop(90);
    exposureMeter.setBounds(exposureSection.removeFromTop(30));
    doseLabel.setBounds(exposureSection.removeFromTop(20));
    timeRemainingLabel.setBounds(exposureSection.removeFromTop(20));
    sessionTimeLabel.setBounds(exposureSection.removeFromTop(20));

    area.removeFromTop(15);

    // Calibration section
    calibrationPanel.setBounds(area.removeFromTop(90));

    area.removeFromTop(15);

    // Auto-mute section
    auto muteSection = area.removeFromTop(55);
    auto muteRow1 = muteSection.removeFromTop(25);
    autoMuteToggle.setBounds(muteRow1.removeFromLeft(120));

    auto muteRow2 = muteSection.removeFromTop(25);
    autoMuteThresholdLabel.setBounds(muteRow2.removeFromLeft(100));
    autoMuteThresholdSlider.setBounds(muteRow2);

    area.removeFromTop(10);

    // Reset button
    resetSessionButton.setBounds(area.removeFromTop(30).withSizeKeepingCentre(140, 28));

    // Warning overlay covers everything
    warningOverlay.setBounds(getLocalBounds());
}

void EarbudEditor::timerCallback()
{
    const float spl = earbud.currentSpl.load();
    const float peak = earbud.currentPeakSpl.load();
    const float dose = earbud.currentDosePercent.load();
    const float leq = earbud.currentLeq.load();
    const float rmsDbfs = earbud.currentRmsDbfs.load();
    const bool muted = earbud.isMuted.load();
    const bool isCalibrated = earbud.isCalibrated();

    // The readout follows the A-Weighting parameter. Leq and dose are always A-weighted.
    const bool aWeighted = earbud.apvts.getRawParameterValue("aWeightingEnabled")->load() > 0.5f;
    const juce::String unit = aWeighted ? " dBA" : " dBZ";

    if (isCalibrated)
    {
        splReadout.setText(juce::String(spl, 1) + unit, juce::dontSendNotification);
        peakReadout.setText("Peak: " + juce::String(peak, 1) + " dB (unweighted)", juce::dontSendNotification);
        leqReadout.setText("Leq: " + juce::String(leq, 1) + " dBA", juce::dontSendNotification);
    }
    else
    {
        splReadout.setText(juce::String(rmsDbfs, 1) + " dBFS", juce::dontSendNotification);
        peakReadout.setText("(not calibrated)", juce::dontSendNotification);
        leqReadout.setText("", juce::dontSendNotification);
    }

    splMeter.setLevel(isCalibrated ? spl : rmsDbfs);
    splMeter.setCalibrated(isCalibrated);

    exposureMeter.setDosePercent(dose);
    doseLabel.setText("Dose: " + juce::String(dose, 1) + "%", juce::dontSendNotification);

    const double remaining = earbud.remainingSeconds.load();
    if (remaining < 86400.0 && isCalibrated)
    {
        int hours = static_cast<int>(remaining / 3600.0);
        int mins = static_cast<int>(std::fmod(remaining, 3600.0) / 60.0);
        timeRemainingLabel.setText("Time remaining: " + juce::String(hours) + "h " + juce::String(mins) + "m",
                                   juce::dontSendNotification);
    }
    else
    {
        timeRemainingLabel.setText("Time remaining: --", juce::dontSendNotification);
    }

    const double elapsed = earbud.sessionSeconds.load();
    int elHours = static_cast<int>(elapsed / 3600.0);
    int elMins = static_cast<int>(std::fmod(elapsed, 3600.0) / 60.0);
    sessionTimeLabel.setText("Session: " + juce::String(elHours) + "h " + juce::String(elMins) + "m",
                              juce::dontSendNotification);

    // Warning overlay logic
    const float warningThreshold = earbud.apvts.getRawParameterValue("warningThreshold")->load();
    const bool showWarning = (isCalibrated && spl > warningThreshold) || dose > 80.0f || muted;
    warningOverlay.setVisible(showWarning);
    if (showWarning)
        warningOverlay.setWarningText(muted ? "AUTO-MUTED" : (dose > 80.0f ? "EXPOSURE WARNING" : "LOUD!"));
}
