#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class EarbudLookAndFeel : public juce::LookAndFeel_V4
{
public:
    EarbudLookAndFeel();

    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool isMouseOver, bool isButtonDown) override;

    void drawLinearSlider(juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
};
