#pragma once

#include <atomic>
#include <juce_audio_basics/juce_audio_basics.h>
#include "ToneGenerator.h"
#include "CalibrationProfile.h"

enum class CalibrationState
{
    Idle,
    PlayingTone,
    Complete
};

/**
    Plays the calibration tone and turns the SPL the user measured into a
    calibration offset.

    Threading: startCalibration(), cancelCalibration(), getState(),
    getProgress() and makeProfile() are for the message thread.
    prepareToPlay() and processBlock() are for the audio thread. The two sides
    talk through atomics only. The tone generator is touched by the audio
    thread alone.
*/
class CalibrationManager
{
public:
    void prepareToPlay(double sampleRate);

    /** Asks the audio thread to start the tone. */
    void startCalibration();

    /** Stops the tone, or dismisses a finished calibration. */
    void cancelCalibration();

    CalibrationState getState() const { return state.load(); }
    float getProgress() const { return progress.load(); }

    /** Audio thread. Returns true if the buffer now holds the calibration
        tone and nothing else. Returns false if the buffer was left alone. */
    bool processBlock(juce::AudioBuffer<float>& output);

    /** Builds a profile from the SPL the user read off their meter while the tone played. */
    static CalibrationProfile makeProfile(float measuredSplDb);

    static constexpr float kCalibrationToneFreq = 1000.0f;
    static constexpr float kCalibrationToneLevel = -20.0f;  // dBFS, peak
    static constexpr float kSineCrestFactorDb = 3.0103f;
    /** Level of the tone on the meter's scale, where 0 dBFS is a mean square of 1. */
    static constexpr float kCalibrationToneRmsLevel = kCalibrationToneLevel - kSineCrestFactorDb;
    static constexpr float kCalibrationDuration = 3.0f;     // seconds

private:
    enum class Request { None, Start, Cancel };

    std::atomic<CalibrationState> state { CalibrationState::Idle };
    std::atomic<Request> request { Request::None };
    std::atomic<float> progress { 0.0f };

    // Audio thread only.
    ToneGenerator toneGen;
    double currentSampleRate = 44100.0;
    int totalToneSamples = 0;
    int playedToneSamples = 0;
};
