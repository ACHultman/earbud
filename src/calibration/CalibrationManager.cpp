#include "CalibrationManager.h"

void CalibrationManager::prepareToPlay(double sampleRate)
{
    currentSampleRate = sampleRate;

    // A tone that was playing at the old sample rate is abandoned.
    toneGen.stop();
    auto expected = CalibrationState::PlayingTone;
    state.compare_exchange_strong(expected, CalibrationState::Idle);
}

void CalibrationManager::startCalibration()
{
    request.store(Request::Start);
}

void CalibrationManager::cancelCalibration()
{
    // A finished calibration is dismissed here, so the caller sees Idle at once.
    auto expected = CalibrationState::Complete;
    if (state.compare_exchange_strong(expected, CalibrationState::Idle))
        return;

    request.store(Request::Cancel);
}

bool CalibrationManager::processBlock(juce::AudioBuffer<float>& output)
{
    switch (request.exchange(Request::None))
    {
        case Request::Start:
            totalToneSamples = static_cast<int>(static_cast<double>(kCalibrationDuration) * currentSampleRate);
            playedToneSamples = 0;
            toneGen.start(kCalibrationToneFreq, kCalibrationToneLevel, currentSampleRate, kCalibrationDuration);
            progress.store(0.0f);
            state.store(CalibrationState::PlayingTone);
            break;

        case Request::Cancel:
            toneGen.stop();
            progress.store(0.0f);
            state.store(CalibrationState::Idle);
            break;

        case Request::None:
            break;
    }

    if (! toneGen.isPlaying())
        return false;

    output.clear();
    toneGen.fillBuffer(output, 0, output.getNumSamples());

    playedToneSamples = juce::jmin(totalToneSamples, playedToneSamples + output.getNumSamples());
    progress.store(totalToneSamples > 0 ? static_cast<float>(playedToneSamples) / static_cast<float>(totalToneSamples)
                                        : 1.0f);

    if (! toneGen.isPlaying())
        state.store(CalibrationState::Complete);

    return true;
}

CalibrationProfile CalibrationManager::makeProfile(float measuredSplDb)
{
    CalibrationProfile profile;
    profile.calibrationFrequencyHz = kCalibrationToneFreq;
    profile.calibrationLevelDbfs = kCalibrationToneLevel;
    profile.measuredSplDb = measuredSplDb;

    // The meter reads the tone at kCalibrationToneRmsLevel. The offset is what
    // must be added to that reading to get the SPL the user measured.
    profile.offsetDb = measuredSplDb - kCalibrationToneRmsLevel;
    profile.calibrated = true;
    return profile;
}
