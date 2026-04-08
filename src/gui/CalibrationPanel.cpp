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
        awaitingSplInput = false;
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
    auto& profile = processor.getActiveProfile();
    if (profile.offsetDb != 0.0f)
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
    auto state = mgr.getState();

    switch (state)
    {
        case CalibrationState::Idle:
            calibrateButton.setEnabled(true);
            cancelButton.setVisible(false);
            if (!awaitingSplInput)
                statusLabel.setText("", juce::dontSendNotification);
            break;

        case CalibrationState::WaitingForMic:
            calibrateButton.setEnabled(false);
            cancelButton.setVisible(true);
            statusLabel.setText("Waiting for sidechain mic... (level: " + juce::String(mgr.getMicLevel(), 1) + " dB)",
                                 juce::dontSendNotification);
            break;

        case CalibrationState::PlayingTone:
        case CalibrationState::Measuring:
            statusLabel.setText("Measuring... " + juce::String(static_cast<int>(mgr.getProgress() * 100)) + "%",
                                 juce::dontSendNotification);
            break;

        case CalibrationState::Complete:
            if (!awaitingSplInput)
            {
                awaitingSplInput = true;
                statusLabel.setText("Done! Enter measured SPL:", juce::dontSendNotification);
                splInputField.setVisible(true);
                applySplButton.setVisible(true);
                profileNameField.setVisible(true);
                cancelButton.setVisible(true);
            }
            break;

        case CalibrationState::Error:
            statusLabel.setText("Error: mic timeout", juce::dontSendNotification);
            cancelButton.setVisible(true);
            break;
    }
}

void CalibrationPanel::startCalibration()
{
    awaitingSplInput = false;
    splInputField.setVisible(false);
    applySplButton.setVisible(false);
    profileNameField.setVisible(false);

    auto& mgr = processor.getCalibrationManager();
    mgr.startCalibration(processor.getSampleRate());

    // Auto-start measurement (user should have sidechain set up already)
    // In a more polished version, we'd wait for the user to confirm mic is ready
    mgr.startMeasurement();
}

void CalibrationPanel::finishCalibration()
{
    auto splText = splInputField.getText();
    float splValue = splText.getFloatValue();

    if (splValue < 20.0f || splValue > 140.0f)
    {
        statusLabel.setText("Enter SPL between 20-140 dB", juce::dontSendNotification);
        return;
    }

    auto& mgr = processor.getCalibrationManager();
    mgr.setMeasuredSpl(splValue);

    auto profile = mgr.getResult();
    auto name = profileNameField.getText();
    profile.name = name.isEmpty() ? "Default" : name;

    processor.setCalibrationProfile(profile);

    profileLabel.setText("Profile: " + profile.name + " (offset: " + juce::String(profile.offsetDb, 1) + " dB)",
                          juce::dontSendNotification);
    statusLabel.setText("Calibrated!", juce::dontSendNotification);

    awaitingSplInput = false;
    splInputField.setVisible(false);
    applySplButton.setVisible(false);
    profileNameField.setVisible(false);
    cancelButton.setVisible(false);

    mgr.cancelCalibration();  // Return to idle
}
