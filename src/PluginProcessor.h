#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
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
    void reset() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;   // keep the double-precision overload visible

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

    //==============================================================================
    // Written by the audio thread, read by the editor.
    std::atomic<float> currentSpl { 0.0f };          // time-weighted, A or Z per the parameter
    std::atomic<float> currentPeakSpl { 0.0f };      // unweighted sample peak
    std::atomic<float> currentRmsDbfs { SplEstimator::kSilenceDbfs };
    std::atomic<float> currentDosePercent { 0.0f };
    std::atomic<float> currentLeq { 0.0f };          // A-weighted, over the session
    std::atomic<double> sessionSeconds { 0.0 };
    std::atomic<double> remainingSeconds { ExposureTracker::kNoLimitSeconds };
    std::atomic<bool> isMuted { false };

    //==============================================================================
    // Message thread.
    CalibrationManager& getCalibrationManager() { return calibrationManager; }
    CalibrationProfile getActiveProfile() const;
    void setCalibrationProfile(const CalibrationProfile& profile);
    bool isCalibrated() const { return calibrated.load(); }
    void resetExposureSession();

    /** Totals as of the last audio block. Safe from any thread except the audio thread. */
    ExposureTracker::Totals getExposureTotals() const;

    /** True if two times in milliseconds since the epoch fall on the same local calendar day. */
    static bool isSameLocalDay(juce::int64 a, juce::int64 b);

    static constexpr int kStateVersion = 1;

    juce::AudioProcessorValueTreeState apvts;

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void processChunk(juce::AudioBuffer<float>& chunk, bool isCalibratedNow);
    void publishExposure();     // call with exposureLock held

    // Parameter values, looked up once.
    std::atomic<float>* autoMuteEnabledParam = nullptr;
    std::atomic<float>* autoMuteThresholdParam = nullptr;
    std::atomic<float>* aWeightingEnabledParam = nullptr;
    std::atomic<float>* integrationTimeParam = nullptr;

    // Audio thread only.
    AWeighting aWeighting;
    SplEstimator weightedEstimator;      // A-weighted path: dose, Leq, dBA readout
    SplEstimator unweightedEstimator;    // Z path: peak, dBZ readout
    AutoMute autoMute;
    ExposureTracker pendingExposure;     // not yet folded into exposureTracker
    juce::AudioBuffer<float> scratchBuffer;
    double currentSampleRate = 44100.0;

    // Shared. The audio thread only ever try-locks.
    mutable juce::SpinLock exposureLock;
    ExposureTracker exposureTracker;
    std::atomic<float> lastWeightedSpl { 0.0f };

    CalibrationManager calibrationManager;
    std::atomic<float> calibrationOffsetDb { 0.0f };
    std::atomic<bool> calibrated { false };

    // Any thread except the audio thread.
    juce::CriticalSection profileLock;
    CalibrationProfile activeProfile;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EarbudProcessor)
};
