#include "ExposureMeter.h"

void ExposureMeter::setDosePercent(float percent)
{
    dosePercent = percent;
    repaint();
}

void ExposureMeter::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Background
    g.setColour(juce::Colour(0xff2a2a3a));
    g.fillRoundedRectangle(bounds, 4.0f);

    // Border
    g.setColour(juce::Colour(0xff444466));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 4.0f, 1.0f);

    // Filled portion
    auto inner = bounds.reduced(2.0f);
    float fillWidth = inner.getWidth() * juce::jlimit(0.0f, 1.0f, dosePercent / 100.0f);

    // Color: green to yellow to red
    juce::Colour barColour;
    if (dosePercent < 50.0f)
        barColour = juce::Colour(0xff4CAF50).interpolatedWith(juce::Colour(0xffFFEB3B), dosePercent / 50.0f);
    else
        barColour = juce::Colour(0xffFFEB3B).interpolatedWith(juce::Colour(0xffF44336), (dosePercent - 50.0f) / 50.0f);

    g.setColour(barColour);
    g.fillRoundedRectangle(inner.withWidth(fillWidth), 3.0f);

    // Percentage text
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    g.drawText(juce::String(dosePercent, 1) + "%", bounds, juce::Justification::centred);
}
