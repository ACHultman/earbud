#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "ToneGenerator.h"
#include "CalibrationProfile.h"

enum class CalibrationState
{
    Idle,
    WaitingForMic,
    PlayingTone,
    Measuring,
    Complete,
    Error
};

class CalibrationManager
{
public:
    void startCalibration(double sampleRate);
    void cancelCalibration();
    void startMeasurement();

    CalibrationState getState() const { return state; }
    float getProgress() const;
    float getMicLevel() const { return micLevelDb; }

    void processCalibrationBlock(
        const juce::AudioBuffer<float>& micInput,
        juce::AudioBuffer<float>& output,
        int numSamples,
        double sampleRate);

    // After calibration, user enters measured SPL or this is computed from mic sensitivity
    void setMeasuredSpl(float splDb);
    CalibrationProfile getResult() const { return result; }

    static constexpr float kCalibrationToneFreq = 1000.0f;
    static constexpr float kCalibrationToneLevel = -20.0f;  // dBFS
    static constexpr float kCalibrationDuration = 3.0f;     // seconds
    static constexpr float kWaitForMicTimeout = 10.0f;      // seconds

private:
    CalibrationState state = CalibrationState::Idle;
    ToneGenerator toneGen;
    CalibrationProfile result;

    // Measurement accumulation
    double micRmsAccumulator = 0.0;
    int measurementSampleCount = 0;
    int targetMeasurementSamples = 0;

    // Mic detection
    float micLevelDb = -100.0f;
    int waitSamplesRemaining = 0;

    double currentSampleRate = 44100.0;
};
