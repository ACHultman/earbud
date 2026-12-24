#include "CalibrationPanel.h"
#include "../PluginProcessor.h"

CalibrationPanel::CalibrationPanel(EarbudProcessor& p)
    : processor(p)
{
    calibrateButton.onClick = [this]() { startCalibration(); };
    addAndMakeVisible(calibrateButton);

    cancelButton.onClick = [this]()
    {
        processor.getCalibrationManager().cancelCalibration();
        awaitingTone = false;
        hideSplInput();
        statusLabel.setText("", juce::dontSendNotification);
    };
    cancelButton.setVisible(false);
    addAndMakeVisible(cancelButton);

    statusLabel.setFont(juce::FontOptions(12.0f));
    statusLabel.setColour(juce::Label::textColourId, juce::Colour(0xffcccccc));
    addAndMakeVisible(statusLabel);

    profileLabel.setFont(juce::FontOptions(12.0f));
    profileLabel.setColour(juce::Label::textColourId, juce::Colour(0xffaaaaaa));
    addAndMakeVisible(profileLabel);

    splInputField.setInputRestrictions(6, "0123456789.");
    splInputField.setTextToShowWhenEmpty("SPL dB", juce::Colour(0xff666666));
    splInputField.setVisible(false);
    addAndMakeVisible(splInputField);

    applySplButton.onClick = [this]() { finishCalibration(); };
    applySplButton.setVisible(false);
    addAndMakeVisible(applySplButton);

    profileNameField.setTextToShowWhenEmpty("Profile name", juce::Colour(0xff666666));
    profileNameField.setVisible(false);
    addAndMakeVisible(profileNameField);

    // Show current profile
    const auto profile = processor.getActiveProfile();
    if (profile.calibrated)
        profileLabel.setText("Profile: " + profile.name + " (offset: " + juce::String(profile.offsetDb, 1) + " dB)",
                              juce::dontSendNotification);
    else
        profileLabel.setText("No calibration profile loaded", juce::dontSendNotification);

    startTimerHz(15);
}

void CalibrationPanel::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour(juce::Colour(0xff252535));
    g.fillRoundedRectangle(bounds, 6.0f);
}

void CalibrationPanel::resized()
{
    auto area = getLocalBounds().reduced(8);

    auto topRow = area.removeFromTop(24);
    calibrateButton.setBounds(topRow.removeFromLeft(80));
    topRow.removeFromLeft(8);
    cancelButton.setBounds(topRow.removeFromLeft(60));
    topRow.removeFromLeft(8);
    statusLabel.setBounds(topRow);

    area.removeFromTop(6);

    auto midRow = area.removeFromTop(24);
    profileLabel.setBounds(midRow);

    area.removeFromTop(6);

    auto bottomRow = area.removeFromTop(24);
    profileNameField.setBounds(bottomRow.removeFromLeft(120));
    bottomRow.removeFromLeft(4);
    splInputField.setBounds(bottomRow.removeFromLeft(70));
    bottomRow.removeFromLeft(4);
    applySplButton.setBounds(bottomRow.removeFromLeft(60));
}

void CalibrationPanel::timerCallback()
{
    auto& mgr = processor.getCalibrationManager();

    switch (mgr.getState())
    {
        case CalibrationState::Idle:
            calibrateButton.setEnabled(true);
            if (! awaitingTone)
            {
                cancelButton.setVisible(false);
                if (! awaitingSplInput)
                    statusLabel.setText("", juce::dontSendNotification);
            }
            break;

        case CalibrationState::PlayingTone:
            awaitingTone = false;
            calibrateButton.setEnabled(false);
            cancelButton.setVisible(true);
            statusLabel.setText("Playing 1 kHz tone... " + juce::String(static_cast<int>(mgr.getProgress() * 100.0f)) + "%",
                                 juce::dontSendNotification);
            break;

        case CalibrationState::Complete:
            awaitingTone = false;
            calibrateButton.setEnabled(true);
            if (! awaitingSplInput)
            {
                awaitingSplInput = true;
                statusLabel.setText("Enter the SPL you read:", juce::dontSendNotification);
                splInputField.setVisible(true);
                applySplButton.setVisible(true);
                profileNameField.setVisible(true);
                cancelButton.setVisible(true);
            }
            break;
    }
}

void CalibrationPanel::hideSplInput()
{
    awaitingSplInput = false;
    splInputField.setVisible(false);
    applySplButton.setVisible(false);
    profileNameField.setVisible(false);
}

void CalibrationPanel::startCalibration()
{
    hideSplInput();

    // The audio thread starts the tone on its next block. If the host is not
    // running audio, nothing plays and the status line says so.
    awaitingTone = true;
    cancelButton.setVisible(true);
    statusLabel.setText("Waiting for the host to run audio...", juce::dontSendNotification);
    processor.getCalibrationManager().startCalibration();
}

void CalibrationPanel::finishCalibration()
{
    const float splValue = splInputField.getText().getFloatValue();

    if (splValue < 20.0f || splValue > 140.0f)
    {
        statusLabel.setText("Enter SPL between 20-140 dB", juce::dontSendNotification);
        return;
    }

    auto profile = CalibrationManager::makeProfile(splValue);
    const auto name = profileNameField.getText();
    profile.name = name.isEmpty() ? "Default" : name;

    processor.setCalibrationProfile(profile);

    profileLabel.setText("Profile: " + profile.name + " (offset: " + juce::String(profile.offsetDb, 1) + " dB)",
                          juce::dontSendNotification);
    statusLabel.setText("Calibrated!", juce::dontSendNotification);

    hideSplInput();
    cancelButton.setVisible(false);
    processor.getCalibrationManager().cancelCalibration();  // back to idle
}
