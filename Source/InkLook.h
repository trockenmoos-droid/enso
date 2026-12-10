#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace enso
{
namespace Ink
{
    const juce::Colour paper      { 0xffece6d8 };
    const juce::Colour paperDark  { 0xffded5c2 };
    const juce::Colour ink        { 0xff141414 };
    const juce::Colour inkSoft    { 0xff3a3936 };
    const juce::Colour pencil     { 0xff8c8a84 };
    const juce::Colour moss       { 0xff2f3b22 };
    const juce::Colour mossMid    { 0xff4a5a35 };
    const juce::Colour lichen     { 0xff9db86a };
    const juce::Colour lichenPale { 0xffc5d89a };
}

/** Smooth 1-D value noise in 0..1 (deterministic). */
float inkNoise (float x, uint32_t seed) noexcept;

/** Hand-made paper: grain, fibres, a soft vignette. */
juce::Image makePaperImage (int w, int h, uint32_t seed, juce::Colour base = Ink::paper);

/** A dry-brush arc (kasure) around a centre. Angles in turns, 0 = 12 o'clock, clockwise. */
void drawBrushArc (juce::Graphics&, juce::Point<float> centre, float radius, float fromTurn, float toTurn,
                   float width, uint32_t seed, juce::Colour colour, float dryness = 0.35f);

/** A slightly uneven hand-drawn rectangle outline. */
void drawRoughRect (juce::Graphics&, juce::Rectangle<float>, juce::Colour, float thickness, uint32_t seed);

class InkLook : public juce::LookAndFeel_V4
{
public:
    InkLook();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;

    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getLabelFont (juce::Label&) override;
    void drawLabel (juce::Graphics&, juce::Label&) override;

    static juce::Font uiFont (float size, bool bold = false);
};

} // namespace enso
