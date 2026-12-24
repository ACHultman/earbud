#include "AWeighting.h"
#include <cmath>
#include <complex>

namespace
{
    // Pole frequencies of the analogue prototype, IEC 61672-1.
    constexpr double kF1 = 20.598997;
    constexpr double kF2 = 107.65265;
    constexpr double kF3 = 737.86223;
    constexpr double kF4 = 12194.217;
    constexpr double kPi = 3.14159265358979323846;
}

void AWeighting::prepareToPlay(double sampleRate, int /*blockSize*/)
{
    jassert(sampleRate > 0.0);
    currentSampleRate = sampleRate;

    // Bilinear transform with s = (1 - z^-1) / (1 + z^-1), pre-warped per pole.
    // The pole frequency is kept below Nyquist so the section stays stable at
    // sample rates the plugin does not otherwise support.
    auto prewarp = [sampleRate](double f)
    {
        return std::tan(kPi * std::min(f, 0.49 * sampleRate) / sampleRate);
    };

    // H(s) = s / (s + w)
    auto highPass = [](double w) { return Section{ 1.0 / (1.0 + w), -1.0 / (1.0 + w), (w - 1.0) / (1.0 + w) }; };
    // H(s) = w / (s + w)
    auto lowPass  = [](double w) { return Section{ w / (1.0 + w), w / (1.0 + w), (w - 1.0) / (1.0 + w) }; };

    sections[0] = highPass(prewarp(kF1));
    sections[1] = highPass(prewarp(kF1));
    sections[2] = highPass(prewarp(kF2));
    sections[3] = highPass(prewarp(kF3));
    sections[4] = lowPass(prewarp(kF4));
    sections[5] = lowPass(prewarp(kF4));

    // Normalise to exactly 0 dB at 1 kHz.
    gain = 1.0;
    gain = std::pow(10.0, -getMagnitudeDb(1000.0) / 20.0);

    reset();
    prepared = true;
}

void AWeighting::reset()
{
    for (auto& channelState : state)
        for (auto& s : channelState)
            s = 0.0;
}

double AWeighting::getMagnitudeDb(double frequencyHz) const
{
    const std::complex<double> zInv = std::polar(1.0, -2.0 * kPi * frequencyHz / currentSampleRate);
    std::complex<double> h(gain, 0.0);

    for (const auto& s : sections)
        h *= (s.b0 + s.b1 * zInv) / (1.0 + s.a1 * zInv);

    return 20.0 * std::log10(std::abs(h));
}

double AWeighting::referenceMagnitudeDb(double frequencyHz)
{
    auto response = [](double f)
    {
        const double f2 = f * f;
        return (kF4 * kF4 * f2 * f2)
               / ((f2 + kF1 * kF1) * (f2 + kF4 * kF4) * std::sqrt((f2 + kF2 * kF2) * (f2 + kF3 * kF3)));
    };

    return 20.0 * std::log10(response(frequencyHz) / response(1000.0));
}

void AWeighting::processBlock(juce::AudioBuffer<float>& buffer)
{
    if (! prepared)
        return;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = juce::jmin(buffer.getNumChannels(), kMaxChannels);

    for (int ch = 0; ch < numChannels; ++ch)
    {
        float* data = buffer.getWritePointer(ch);
        double* s = state[ch];

        for (int i = 0; i < numSamples; ++i)
        {
            double x = gain * static_cast<double>(data[i]);

            // Transposed direct form II, first order.
            for (int k = 0; k < kNumSections; ++k)
            {
                const double y = sections[k].b0 * x + s[k];
                s[k] = sections[k].b1 * x - sections[k].a1 * y;
                x = y;
            }

            data[i] = static_cast<float>(x);
        }
    }
}
