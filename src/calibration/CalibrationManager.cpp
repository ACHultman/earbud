#include "CalibrationManager.h"
#include <cmath>

void CalibrationManager::startCalibration(double sampleRate)
{
    currentSampleRate = sampleRate;
    state = CalibrationState::WaitingForMic;
    micRmsAccumulator = 0.0;
    measurementSampleCount = 0;
    targetMeasurementSamples = static_cast<int>(kCalibrationDuration * sampleRate);
    waitSamplesRemaining = static_cast<int>(kWaitForMicTimeout * sampleRate);
    micLevelDb = -100.0f;
    result = CalibrationProfile();
    result.calibrationFrequencyHz = kCalibrationToneFreq;
    result.calibrationLevelDbfs = kCalibrationToneLevel;
}

void CalibrationManager::cancelCalibration()
{
    state = CalibrationState::Idle;
    toneGen.stop();
}

void CalibrationManager::startMeasurement()
{
    if (state == CalibrationState::WaitingForMic)
    {
        state = CalibrationState::PlayingTone;
        toneGen.start(kCalibrationToneFreq, kCalibrationToneLevel,
                      currentSampleRate, kCalibrationDuration);
        micRmsAccumulator = 0.0;
        measurementSampleCount = 0;
    }
}

float CalibrationManager::getProgress() const
{
    if (state == CalibrationState::PlayingTone || state == CalibrationState::Measuring)
    {
        if (targetMeasurementSamples <= 0) return 0.0f;
        return static_cast<float>(measurementSampleCount) / static_cast<float>(targetMeasurementSamples);
    }
    if (state == CalibrationState::Complete)
        return 1.0f;
    return 0.0f;
}

void CalibrationManager::processCalibrationBlock(
    const juce::AudioBuffer<float>& micInput,
    juce::AudioBuffer<float>& output,
    int numSamples,
    double sampleRate)
{
    switch (state)
    {
        case CalibrationState::WaitingForMic:
        {
            // Check for mic signal
            if (micInput.getNumChannels() > 0)
            {
                float rms = 0.0f;
                const float* mic = micInput.getReadPointer(0);
                for (int i = 0; i < numSamples; ++i)
                    rms += mic[i] * mic[i];
                rms = std::sqrt(rms / static_cast<float>(numSamples));
                micLevelDb = (rms > 1e-10f) ? 20.0f * std::log10(rms) : -100.0f;
            }

            // Silence output while waiting
            output.clear();

            waitSamplesRemaining -= numSamples;
            if (waitSamplesRemaining <= 0)
                state = CalibrationState::Error;
            break;
        }

        case CalibrationState::PlayingTone:
            state = CalibrationState::Measuring;
            // fall through to Measuring
            [[fallthrough]];

        case CalibrationState::Measuring:
        {
            // Clear output and add calibration tone
            output.clear();
            toneGen.fillBuffer(output, 0, numSamples);

            // Measure mic input
            if (micInput.getNumChannels() > 0)
            {
                const float* mic = micInput.getReadPointer(0);
                for (int i = 0; i < numSamples; ++i)
                    micRmsAccumulator += static_cast<double>(mic[i]) * static_cast<double>(mic[i]);
                measurementSampleCount += numSamples;
            }

            // Update mic level for UI
            if (micInput.getNumChannels() > 0)
            {
                float rms = 0.0f;
                const float* mic = micInput.getReadPointer(0);
                for (int i = 0; i < numSamples; ++i)
                    rms += mic[i] * mic[i];
                rms = std::sqrt(rms / static_cast<float>(numSamples));
                micLevelDb = (rms > 1e-10f) ? 20.0f * std::log10(rms) : -100.0f;
            }

            if (!toneGen.isPlaying())
                state = CalibrationState::Complete;

            break;
        }

        case CalibrationState::Complete:
        case CalibrationState::Error:
        case CalibrationState::Idle:
            output.clear();
            break;
    }
}

void CalibrationManager::setMeasuredSpl(float splDb)
{
    if (state == CalibrationState::Complete)
    {
        result.measuredSplDb = splDb;
        // Offset = measured SPL - digital level of calibration tone
        // e.g., if tone was -20 dBFS and measured SPL was 74 dB, offset = 94
        // so any future dBFS reading + 94 = SPL
        result.offsetDb = splDb - kCalibrationToneLevel;
    }
}
