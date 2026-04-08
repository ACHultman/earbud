#include "WarningOverlay.h"
#include <cmath>

WarningOverlay::WarningOverlay()
{
    setInterceptsMouseClicks(false, false);
    startTimerHz(30);
}

void WarningOverlay::setWarningText(const juce::String& text)
{
    warningText = text;
    pulsing = true;
}

void WarningOverlay::timerCallback()
{
    if (isVisible() && pulsing)
    {
        pulsePhase += 0.15f;
        alpha = 0.15f + 0.1f * std::sin(pulsePhase);
        repaint();
    }
}

void WarningOverlay::paint(juce::Graphics& g)
{
    if (!isVisible())
        return;

    // Semi-transparent red overlay
    g.setColour(juce::Colour(0xffFF0000).withAlpha(alpha));
    g.fillAll();

    // Warning text
    g.setColour(juce::Colours::white.withAlpha(std::min(alpha * 4.0f, 1.0f)));
    g.setFont(juce::FontOptions(28.0f, juce::Font::bold));
    g.drawText(warningText, getLocalBounds(), juce::Justification::centred);
}
