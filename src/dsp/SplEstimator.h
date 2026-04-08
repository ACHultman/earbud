#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

class SplEstimator
{
public:
    void prepareToPlay(double sampleRate, int blockSize);
    void processBlock(const juce::AudioBuffer<float>& buffer);

    float getCurrentRmsDbfs() const { return rmsDbfs; }
    float getCurrentPeakDbfs() const { return peakDbfs; }
    float getCurrentSplDba() const { return rmsDbfs + calibrationOffset; }
    float getCurrentPeakSplDba() const { return peakDbfs + calibrationOffset; }

    void setCalibrationOffset(float offsetDb) { calibrationOffset = offsetDb; }
    void setIntegrationTimeMs(float ms);

private:
    float rmsDbfs = -100.0f;
    float peakDbfs = -100.0f;
    float calibrationOffset = 0.0f;

    // Exponential moving average for RMS
    float rmsSquaredSmoothed = 0.0f;
    float smoothingCoeff = 0.0f;

    // Peak with decay
    float peakHold = 0.0f;
    float peakDecayRate = 0.0f;

    double currentSampleRate = 44100.0;
    float integrationTimeMs = 125.0f;  // "Fast" by default
};
