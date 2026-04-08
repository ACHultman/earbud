#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>

#include "dsp/AWeighting.h"
#include "dsp/SplEstimator.h"
#include "dsp/ExposureTracker.h"
#include "dsp/AutoMute.h"
#include "calibration/CalibrationManager.h"
#include "calibration/CalibrationProfile.h"

class EarbudProcessor : public juce::AudioProcessor
{
public:
    EarbudProcessor();
    ~EarbudProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    // Thread-safe values for GUI
    std::atomic<float> currentSplDba{0.0f};
    std::atomic<float> currentPeakSplDba{0.0f};
    std::atomic<float> currentDosePercent{0.0f};
    std::atomic<float> currentLeq{0.0f};
    std::atomic<float> currentRmsDbfs{-100.0f};
    std::atomic<bool>  isMuted{false};

    // Public access for editor
    CalibrationManager& getCalibrationManager() { return calibrationManager; }
    CalibrationProfile& getActiveProfile() { return activeProfile; }
    ExposureTracker& getExposureTracker() { return exposureTracker; }

    void setCalibrationProfile(const CalibrationProfile& profile);
    void resetExposureSession();

    juce::AudioProcessorValueTreeState apvts;

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    AWeighting aWeighting;
    SplEstimator splEstimator;
    ExposureTracker exposureTracker;
    AutoMute autoMute;
    CalibrationManager calibrationManager;
    CalibrationProfile activeProfile;

    juce::AudioBuffer<float> scratchBuffer;
    double currentSampleRate = 44100.0;
    int currentBlockSize = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EarbudProcessor)
};
