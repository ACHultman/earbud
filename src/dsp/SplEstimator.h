#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

/**
    Level estimator for one audio path.

    Levels are in dBFS relative to a mean square of 1.0, so a full-scale sine
    reads -3.01 dBFS. The calibration offset is the sound pressure level that
    corresponds to 0 dBFS on this scale.

    Each channel feeds one ear, so channels are measured separately and the
    loudest channel is reported. Averaging the channels would under-read a
    signal that is panned to one side by 3 dB.

    Three quantities are produced per processBlock() call:
      - the exponentially time-weighted level (IEC 61672-1 Fast or Slow),
      - the equivalent level of the block itself (plain mean square),
      - the sample peak, held with a 20 dB/s decay.

    Not thread safe. No allocation anywhere.
*/
class SplEstimator
{
public:
    static constexpr int kMaxChannels = 2;
    static constexpr float kSilenceDbfs = -100.0f;

    void prepareToPlay(double sampleRate, int blockSize);
    void reset();

    void processBlock(const juce::AudioBuffer<float>& buffer);

    /** Time-weighted level of the loudest channel. */
    float getCurrentRmsDbfs() const { return rmsDbfs; }
    float getCurrentSpl() const { return rmsDbfs + calibrationOffset; }

    /** Equivalent level of the most recent block, loudest channel. */
    float getBlockLeqDbfs() const { return blockLeqDbfs; }
    float getBlockLeqSpl() const { return blockLeqDbfs + calibrationOffset; }

    /** Held sample peak across all channels. Not a true (inter-sample) peak. */
    float getCurrentPeakDbfs() const { return peakDbfs; }
    float getCurrentPeakSpl() const { return peakDbfs + calibrationOffset; }

    void setCalibrationOffset(float offsetDb) { calibrationOffset = offsetDb; }

    /** Time constant of the exponential weighting: 125 ms is Fast, 1000 ms is Slow. */
    void setIntegrationTimeMs(float ms);

private:
    void updateCoefficients();

    float rmsDbfs = kSilenceDbfs;
    float blockLeqDbfs = kSilenceDbfs;
    float peakDbfs = kSilenceDbfs;
    float calibrationOffset = 0.0f;

    double meanSquare[kMaxChannels] = {};
    double smoothingCoeff = 0.0;

    double peakHold = 0.0;
    double peakDecayPerSample = 1.0;

    double currentSampleRate = 0.0;
    float integrationTimeMs = 125.0f;
};
