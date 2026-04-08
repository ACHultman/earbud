#include "SplMeter.h"

SplMeter::SplMeter() {}

void SplMeter::setLevel(float levelDb)
{
    currentLevel = levelDb;
    if (levelDb > peakLevel)
        peakLevel = levelDb;
    else
        peakLevel -= 0.3f;  // Slow decay per timer tick
    repaint();
}

float SplMeter::levelToNormalized(float db) const
{
    // Map range: -60 dB to +6 dB (for dBFS) or 30 to 130 (for SPL)
    float minDb, maxDb;
    if (isCalibrated)
    {
        minDb = 30.0f;
        maxDb = 130.0f;
    }
    else
    {
        minDb = -60.0f;
        maxDb = 6.0f;
    }

    return juce::jlimit(0.0f, 1.0f, (db - minDb) / (maxDb - minDb));
}

void SplMeter::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const float cornerSize = 4.0f;

    // Background
    g.setColour(juce::Colour(0xff2a2a3a));
    g.fillRoundedRectangle(bounds, cornerSize);

    // Border
    g.setColour(juce::Colour(0xff444466));
    g.drawRoundedRectangle(bounds.reduced(0.5f), cornerSize, 1.0f);

    auto meterBounds = bounds.reduced(3.0f);
    float normalized = levelToNormalized(currentLevel);
    float filledHeight = meterBounds.getHeight() * normalized;

    // Gradient fill from bottom
    auto filledRect = meterBounds.withTop(meterBounds.getBottom() - filledHeight);

    // Color zones
    if (isCalibrated)
    {
        // SPL-based coloring
        juce::Colour meterColour;
        if (currentLevel < 70.0f)
            meterColour = juce::Colour(0xff4CAF50);  // Green
        else if (currentLevel < 85.0f)
            meterColour = juce::Colour(0xffFFEB3B);  // Yellow
        else if (currentLevel < 100.0f)
            meterColour = juce::Colour(0xffFF9800);  // Orange
        else
            meterColour = juce::Colour(0xffF44336);  // Red

        g.setColour(meterColour);
    }
    else
    {
        // dBFS coloring - green to red gradient
        juce::Colour meterColour;
        if (currentLevel < -12.0f)
            meterColour = juce::Colour(0xff4CAF50);
        else if (currentLevel < -6.0f)
            meterColour = juce::Colour(0xffFFEB3B);
        else if (currentLevel < 0.0f)
            meterColour = juce::Colour(0xffFF9800);
        else
            meterColour = juce::Colour(0xffF44336);

        g.setColour(meterColour);
    }

    g.fillRect(filledRect);

    // Peak hold indicator
    float peakNorm = levelToNormalized(peakLevel);
    float peakY = meterBounds.getBottom() - meterBounds.getHeight() * peakNorm;
    g.setColour(juce::Colours::white);
    g.fillRect(meterBounds.getX(), peakY, meterBounds.getWidth(), 2.0f);

    // Scale markings
    g.setFont(juce::FontOptions(9.0f));
    g.setColour(juce::Colour(0xff888888));

    if (isCalibrated)
    {
        for (float db : {40.0f, 60.0f, 70.0f, 85.0f, 100.0f, 120.0f})
        {
            float y = meterBounds.getBottom() - meterBounds.getHeight() * levelToNormalized(db);
            g.drawText(juce::String(static_cast<int>(db)), static_cast<int>(meterBounds.getX()),
                       static_cast<int>(y - 5), static_cast<int>(meterBounds.getWidth()), 10,
                       juce::Justification::centred);
        }
    }
}
