#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

/**
    A-weighting filter (IEC 61672-1, equation for the A frequency weighting).

    The analogue prototype has four zeros at DC, a double pole at 20.6 Hz,
    single poles at 107.7 Hz and 737.9 Hz, and a double pole at 12194 Hz.
    Each pole is mapped to a first-order digital section with a bilinear
    transform that is pre-warped at that pole's own frequency. The cascade is
    then scaled so that the digital response at 1 kHz is exactly 0 dB.

    All state and coefficients are double precision. The 20.6 Hz double pole
    sits very close to z = 1 at high sample rates and loses accuracy as a
    single-precision biquad.

    Not thread safe. prepareToPlay() and reset() must not run concurrently
    with processBlock(). No allocation anywhere.
*/
class AWeighting
{
public:
    static constexpr int kMaxChannels = 2;
    static constexpr int kNumSections = 6;

    void prepareToPlay(double sampleRate, int blockSize);
    void processBlock(juce::AudioBuffer<float>& buffer);
    void reset();

    /** Magnitude in dB of this digital filter at the given frequency. */
    double getMagnitudeDb(double frequencyHz) const;

    /** Magnitude in dB of the analogue A-weighting curve, normalised to 0 dB at 1 kHz. */
    static double referenceMagnitudeDb(double frequencyHz);

private:
    struct Section
    {
        double b0 = 1.0, b1 = 0.0, a1 = 0.0;
    };

    Section sections[kNumSections];
    double state[kMaxChannels][kNumSections] = {};
    double gain = 1.0;
    double currentSampleRate = 0.0;
    bool prepared = false;
};
