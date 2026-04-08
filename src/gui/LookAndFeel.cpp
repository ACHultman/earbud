#include "LookAndFeel.h"

EarbudLookAndFeel::EarbudLookAndFeel()
{
    // Dark theme colors
    setColour(juce::ResizableWindow::backgroundColourId, juce::Colour(0xff1e1e2e));
    setColour(juce::Label::textColourId, juce::Colours::white);
    setColour(juce::TextButton::buttonColourId, juce::Colour(0xff3a3a5c));
    setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    setColour(juce::Slider::backgroundColourId, juce::Colour(0xff2a2a3a));
    setColour(juce::Slider::trackColourId, juce::Colour(0xff6366f1));
    setColour(juce::Slider::thumbColourId, juce::Colours::white);
    setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff2a2a3a));
    setColour(juce::TextEditor::textColourId, juce::Colours::white);
    setColour(juce::TextEditor::outlineColourId, juce::Colour(0xff444466));
    setColour(juce::ToggleButton::textColourId, juce::Colours::white);
    setColour(juce::ToggleButton::tickColourId, juce::Colour(0xff6366f1));
}

void EarbudLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                              const juce::Colour& backgroundColour,
                                              bool isMouseOver, bool isButtonDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    auto baseColour = backgroundColour;

    if (isButtonDown)
        baseColour = baseColour.brighter(0.2f);
    else if (isMouseOver)
        baseColour = baseColour.brighter(0.1f);

    g.setColour(baseColour);
    g.fillRoundedRectangle(bounds, 4.0f);

    g.setColour(juce::Colour(0xff555577));
    g.drawRoundedRectangle(bounds, 4.0f, 1.0f);
}

void EarbudLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                                          float sliderPos, float /*minSliderPos*/, float /*maxSliderPos*/,
                                          juce::Slider::SliderStyle, juce::Slider& slider)
{
    auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                          static_cast<float>(width), static_cast<float>(height));
    auto trackBounds = bounds.reduced(0.0f, bounds.getHeight() * 0.35f);

    // Track background
    g.setColour(slider.findColour(juce::Slider::backgroundColourId));
    g.fillRoundedRectangle(trackBounds, 3.0f);

    // Filled track
    g.setColour(slider.findColour(juce::Slider::trackColourId));
    g.fillRoundedRectangle(trackBounds.withWidth(sliderPos - static_cast<float>(x)), 3.0f);

    // Thumb
    float thumbSize = 14.0f;
    g.setColour(slider.findColour(juce::Slider::thumbColourId));
    g.fillEllipse(sliderPos - thumbSize / 2.0f, bounds.getCentreY() - thumbSize / 2.0f,
                  thumbSize, thumbSize);
}
