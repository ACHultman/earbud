#include "AWeighting.h"
#include <cmath>

void AWeighting::prepareToPlay(double sampleRate, int /*blockSize*/)
{
    currentSampleRate = sampleRate;
    computeCoefficients(sampleRate);
    prepared = true;
}

void AWeighting::reset()
{
    for (int i = 0; i < kNumStages; ++i)
    {
        stages[i].reset();
        stagesR[i].reset();
    }
}

void AWeighting::computeCoefficients(double fs)
{
    // IEC 61672:2003 A-weighting filter
    // Analog prototype pole/zero frequencies:
    //   f1 = 20.598997  Hz  (double pole)
    //   f2 = 107.65265  Hz  (single pole)
    //   f3 = 737.86223  Hz  (single pole)
    //   f4 = 12194.217  Hz  (double pole)
    //   plus 2 zeros at 0 Hz (DC blocking, from s^4 numerator)
    //
    // We implement this as 4 biquad stages using pre-warped bilinear transform.

    const double pi = juce::MathConstants<double>::pi;

    // Pre-warp analog frequencies to digital
    auto prewarp = [&](double f) { return std::tan(pi * f / fs); };

    double w1 = prewarp(20.598997);
    double w2 = prewarp(107.65265);
    double w3 = prewarp(737.86223);
    double w4 = prewarp(12194.217);

    // Stage 1: High-pass second-order (double pole at f1, double zero at DC)
    // H(s) = s^2 / (s + w1)^2
    {
        double a0 = 1.0 + 2.0 * w1 + w1 * w1;
        float b0 = static_cast<float>(1.0 / a0);
        float b1 = static_cast<float>(-2.0 / a0);
        float b2 = static_cast<float>(1.0 / a0);
        float a1 = static_cast<float>((2.0 * w1 * w1 - 2.0) / a0);
        float a2 = static_cast<float>((1.0 - 2.0 * w1 + w1 * w1) / a0);

        auto coeffs = juce::dsp::IIR::Coefficients<float>::Ptr(
            new juce::dsp::IIR::Coefficients<float>(b0, b1, b2, 1.0f, a1, a2));
        stages[0].coefficients = coeffs;
        stagesR[0].coefficients = coeffs;
    }

    // Stage 2: Low-pass second-order (double pole at f4)
    // H(s) = w4^2 / (s + w4)^2
    {
        double a0 = 1.0 + 2.0 * w4 + w4 * w4;
        float b0 = static_cast<float>(w4 * w4 / a0);
        float b1 = static_cast<float>(2.0 * w4 * w4 / a0);
        float b2 = static_cast<float>(w4 * w4 / a0);
        float a1 = static_cast<float>((2.0 * w4 * w4 - 2.0) / a0);
        float a2 = static_cast<float>((1.0 - 2.0 * w4 + w4 * w4) / a0);

        auto coeffs = juce::dsp::IIR::Coefficients<float>::Ptr(
            new juce::dsp::IIR::Coefficients<float>(b0, b1, b2, 1.0f, a1, a2));
        stages[1].coefficients = coeffs;
        stagesR[1].coefficients = coeffs;
    }

    // Stage 3: High-pass first-order at f2 (single pole, single zero at DC)
    // Implemented as biquad with one unity pair
    // H(s) = s / (s + w2)
    {
        double a0 = 1.0 + w2;
        float b0 = static_cast<float>(1.0 / a0);
        float b1 = static_cast<float>(-1.0 / a0);
        float b2 = 0.0f;
        float a1 = static_cast<float>((w2 - 1.0) / a0);
        float a2 = 0.0f;

        auto coeffs = juce::dsp::IIR::Coefficients<float>::Ptr(
            new juce::dsp::IIR::Coefficients<float>(b0, b1, b2, 1.0f, a1, a2));
        stages[2].coefficients = coeffs;
        stagesR[2].coefficients = coeffs;
    }

    // Stage 4: High-pass first-order at f3 (single pole, single zero at DC)
    // H(s) = s / (s + w3)
    {
        double a0 = 1.0 + w3;
        float b0 = static_cast<float>(1.0 / a0);
        float b1 = static_cast<float>(-1.0 / a0);
        float b2 = 0.0f;
        float a1 = static_cast<float>((w3 - 1.0) / a0);
        float a2 = 0.0f;

        auto coeffs = juce::dsp::IIR::Coefficients<float>::Ptr(
            new juce::dsp::IIR::Coefficients<float>(b0, b1, b2, 1.0f, a1, a2));
        stages[3].coefficients = coeffs;
        stagesR[3].coefficients = coeffs;
    }

    // Note: The overall gain normalization for A-weighting (so that 1 kHz = 0 dB)
    // is handled by computing the filter response at 1 kHz and applying a
    // compensating gain. For real-time use, we normalize post-measurement in
    // SplEstimator by computing the 1 kHz gain once at prepareToPlay.
}

void AWeighting::processBlock(juce::AudioBuffer<float>& buffer)
{
    if (!prepared)
        return;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    for (int ch = 0; ch < numChannels; ++ch)
    {
        float* data = buffer.getWritePointer(ch);
        auto& filterBank = (ch == 0) ? stages : stagesR;

        for (int stage = 0; stage < kNumStages; ++stage)
        {
            for (int i = 0; i < numSamples; ++i)
                data[i] = filterBank[stage].processSample(data[i]);
        }
    }
}
