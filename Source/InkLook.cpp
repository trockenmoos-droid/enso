#include "InkLook.h"
#include <cmath>
#include <vector>

namespace enso
{
static inline uint32_t hash32 (uint32_t x) noexcept
{
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

static inline float hashFloat (uint32_t x) noexcept { return (float) (hash32 (x) & 0xffffff) / 16777215.0f; }

float inkNoise (float x, uint32_t seed) noexcept
{
    const float fl = std::floor (x);
    const auto  i  = (uint32_t) (int32_t) fl;
    float t = x - fl;
    t = t * t * (3.0f - 2.0f * t);
    const float a = hashFloat (i * 747796405u + seed);
    const float b = hashFloat ((i + 1) * 747796405u + seed);
    return a + (b - a) * t;
}

juce::Image makePaperImage (int w, int h, uint32_t seed, juce::Colour base)
{
    w = juce::jmax (1, w); h = juce::jmax (1, h);
    std::vector<float> lum ((size_t) (w * h), 0.0f);   // brightness offset per pixel

    // fibres of hand-made paper (plotted directly, no path rendering)
    juce::Random rnd ((juce::int64) seed);
    const int fibres = (w * h) / 1400;
    for (int i = 0; i < fibres; ++i)
    {
        const float x = rnd.nextFloat() * (float) w, y = rnd.nextFloat() * (float) h;
        const float len = 6.0f + rnd.nextFloat() * 26.0f;
        const float ang = rnd.nextFloat() * juce::MathConstants<float>::twoPi;
        const float bend = (rnd.nextFloat() - 0.5f) * 1.2f;
        const float amount = (rnd.nextFloat() < 0.6f ? -1.0f : 0.8f) * (6.0f + 8.0f * rnd.nextFloat());
        const int n = (int) (len * 2.0f);
        for (int k = 0; k <= n; ++k)
        {
            const float t = (float) k / (float) n;
            const float a = ang + bend * t;
            const int px = (int) (x + std::cos (a) * len * t), py = (int) (y + std::sin (a) * len * t);
            if (px >= 0 && py >= 0 && px < w && py < h)
                lum[(size_t) (py * w + px)] = amount;
        }
    }

    juce::Image img (juce::Image::RGB, w, h, false);
    juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
    const float br = base.getFloatRed() * 255.0f, bg = base.getFloatGreen() * 255.0f, bb = base.getFloatBlue() * 255.0f;
    const float cx = (float) w * 0.5f, cy = (float) h * 0.5f, maxD = std::sqrt (cx * cx + cy * cy);
    for (int y = 0; y < h; ++y)
    {
        const float rowMottle = inkNoise ((float) y * 0.013f, seed + 11) - 0.5f;
        for (int x = 0; x < w; ++x)
        {
            const float mottle = (inkNoise ((float) x * 0.011f + rowMottle * 3.0f, seed + 3) - 0.5f) * 7.0f + rowMottle * 5.0f;
            const float grain  = (hashFloat ((uint32_t) (x * 73856093) ^ (uint32_t) (y * 19349663) ^ seed) - 0.5f) * 9.0f;
            const float dx = (float) x - cx, dy = (float) y - cy;
            const float vig = 1.0f - 0.13f * std::pow (std::sqrt (dx * dx + dy * dy) / maxD, 2.2f);
            const float d = mottle + grain + lum[(size_t) (y * w + x)];
            bd.setPixelColour (x, y, juce::Colour ((juce::uint8) juce::jlimit (0.0f, 255.0f, (br + d) * vig),
                                                   (juce::uint8) juce::jlimit (0.0f, 255.0f, (bg + d) * vig),
                                                   (juce::uint8) juce::jlimit (0.0f, 255.0f, (bb + d * 1.1f) * vig)));
        }
    }
    return img;
}

void drawBrushArc (juce::Graphics& g, juce::Point<float> c, float radius, float fromTurn, float toTurn,
                   float width, uint32_t seed, juce::Colour colour, float dryness)
{
    const float span = toTurn - fromTurn;
    if (std::abs (span) < 1.0e-4f) return;
    const float arcLen = std::abs (span) * juce::MathConstants<float>::twoPi * radius;
    const int n = juce::jmax (8, (int) (arcLen / 1.6f));
    constexpr int bristles = 7;
    auto pt = [&] (float turn, float rad)
    {
        const float a = turn * juce::MathConstants<float>::twoPi;
        return juce::Point<float> (c.x + rad * std::sin (a), c.y - rad * std::cos (a));
    };

    for (int i = 0; i < n; ++i)
    {
        const float t0 = (float) i / (float) n, t1 = (float) (i + 1) / (float) n;
        const float land = juce::jmin (1.0f, t0 / 0.05f);
        const float w = width * (0.35f + 0.65f * land) * (1.0f - 0.5f * t0);
        const float dry = dryness * (0.35f + 1.3f * t0);
        const float a0 = fromTurn + span * t0, a1 = fromTurn + span * t1;
        for (int b = 0; b < bristles; ++b)
        {
            const float o = ((float) b / (float) (bristles - 1) - 0.5f) * w;
            const float nz = inkNoise ((float) i * 0.18f + (float) b * 13.7f, seed + (uint32_t) b * 101u);
            if (nz < dry) continue;
            g.setColour (colour.withMultipliedAlpha (0.55f + 0.45f * nz));
            g.drawLine (juce::Line<float> (pt (a0, radius + o), pt (a1, radius + o)), juce::jmax (0.8f, w / bristles * 1.7f));
        }
    }
}

void drawRoughRect (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col, float thickness, uint32_t seed)
{
    auto jit = [&] (int k) { return (hashFloat (seed * 31u + (uint32_t) k) - 0.5f) * 1.6f; };
    const juce::Point<float> p[4] = { r.getTopLeft(), r.getTopRight(), r.getBottomRight(), r.getBottomLeft() };
    g.setColour (col);
    for (int e = 0; e < 4; ++e)
    {
        auto a = p[e], b = p[(e + 1) % 4];
        juce::Path path;
        path.startNewSubPath (a.x + jit (e * 4), a.y + jit (e * 4 + 1));
        const auto mid = (a + b) * 0.5f;
        path.quadraticTo (mid.x + jit (e * 4 + 2), mid.y + jit (e * 4 + 3), b.x + jit (e * 4 + 5), b.y + jit (e * 4 + 6));
        g.strokePath (path, juce::PathStrokeType (thickness * (0.8f + 0.4f * hashFloat (seed + (uint32_t) e)), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

// ---------------------------------------------------------------------------
InkLook::InkLook()
{
    setColour (juce::ResizableWindow::backgroundColourId, Ink::paper);
    setColour (juce::Label::textColourId, Ink::moss);
    setColour (juce::Slider::textBoxTextColourId, Ink::moss);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, Ink::lichenPale);
    setColour (juce::TextButton::textColourOffId, Ink::ink);
    setColour (juce::TextButton::textColourOnId, Ink::lichenPale);
    setColour (juce::ComboBox::textColourId, Ink::ink);
    setColour (juce::ComboBox::arrowColourId, Ink::ink);
    setColour (juce::PopupMenu::backgroundColourId, Ink::paper);
    setColour (juce::PopupMenu::textColourId, Ink::ink);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Ink::moss);
    setColour (juce::PopupMenu::highlightedTextColourId, Ink::lichenPale);
    setColour (juce::TextEditor::textColourId, Ink::ink);
    setColour (juce::TextEditor::backgroundColourId, Ink::paper);
    setColour (juce::TextEditor::highlightColourId, Ink::lichenPale);
    setColour (juce::CaretComponent::caretColourId, Ink::moss);
    setColour (juce::AlertWindow::backgroundColourId, Ink::paper);
    setColour (juce::AlertWindow::textColourId, Ink::ink);
    setColour (juce::TooltipWindow::backgroundColourId, Ink::moss);
    setColour (juce::TooltipWindow::textColourId, Ink::lichenPale);
    setColour (juce::TooltipWindow::outlineColourId, Ink::moss);
}

juce::Font InkLook::uiFont (float size, bool bold)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

void InkLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                float startAngle, float endAngle, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat();
    const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - 5.0f;
    const auto c = bounds.getCentre();
    const auto seed = (uint32_t) s.getName().hashCode();

    // pencil guide
    g.setColour (Ink::pencil.withAlpha (s.isEnabled() ? 0.45f : 0.2f));
    juce::Path guide;
    guide.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, endAngle, true);
    g.strokePath (guide, juce::PathStrokeType (0.8f));

    const float twoPi = juce::MathConstants<float>::twoPi;
    const float from = startAngle / twoPi, to = (startAngle + pos * (endAngle - startAngle)) / twoPi;
    // bipolar knobs (pan, pitch) start the brush in the middle
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float origin = bipolar ? (startAngle + 0.5f * (endAngle - startAngle)) / twoPi : from;
    if (std::abs (to - origin) > 0.002f)
        drawBrushArc (g, c, r, origin, to, r * 0.36f, seed, Ink::ink.withAlpha (s.isEnabled() ? 1.0f : 0.35f), 0.3f);

    const float a = to * twoPi;
    g.setColour (Ink::lichen);
    g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ c.x + r * std::sin (a), c.y - r * std::cos (a) }));
}

juce::Label* InkLook::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (uiFont (11.5f));
    l->setColour (juce::Label::textColourId, Ink::moss);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    return l;
}

void InkLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const auto seed = (uint32_t) b.getName().hashCode() + (uint32_t) b.getButtonText().hashCode();
    const bool on = b.getToggleState();
    if (on)
    {
        const bool accent = (bool) b.getProperties().getWithDefault ("accent", false);
        g.setColour (accent ? Ink::lichen : Ink::moss);
        g.fillRect (r.reduced (1.0f));
    }
    else if (over || down)
    {
        g.setColour (Ink::lichenPale.withAlpha (down ? 0.75f : 0.45f));
        g.fillRect (r.reduced (1.0f));
    }
    drawRoughRect (g, r, Ink::ink.withAlpha (b.isEnabled() ? 0.8f : 0.3f), 1.2f, seed);
}

juce::Font InkLook::getTextButtonFont (juce::TextButton&, int h) { return uiFont (juce::jmin (13.5f, (float) h * 0.55f)); }

void InkLook::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool on = b.getToggleState();
    const bool accent = (bool) b.getProperties().getWithDefault ("accent", false);
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour ((on ? (accent ? Ink::ink : Ink::lichenPale) : Ink::ink).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (3, 1), juce::Justification::centred, 1);
}

void InkLook::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat();
    auto box = r.removeFromLeft (r.getHeight()).reduced (4.0f);
    drawRoughRect (g, box, Ink::ink.withAlpha (0.8f), 1.2f, (uint32_t) b.getName().hashCode());
    if (b.getToggleState())
    {
        g.setColour (Ink::moss);
        g.fillRect (box.reduced (3.0f));
    }
    else if (over)
    {
        g.setColour (Ink::lichenPale.withAlpha (0.5f));
        g.fillRect (box.reduced (3.0f));
    }
    g.setColour (Ink::ink);
    g.setFont (uiFont (13.0f));
    g.drawFittedText (b.getButtonText(), r.toNearestInt().withTrimmedLeft (4), juce::Justification::centredLeft, 1);
}

void InkLook::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& cb)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.5f);
    if (cb.isMouseOver (true))
    {
        g.setColour (Ink::lichenPale.withAlpha (0.35f));
        g.fillRect (r);
    }
    drawRoughRect (g, r, Ink::ink.withAlpha (0.8f), 1.2f, (uint32_t) cb.getName().hashCode() + 7u);
    juce::Path tri;
    const float ax = (float) w - 13.0f, ay = (float) h * 0.5f;
    tri.addTriangle (ax - 4.5f, ay - 2.5f, ax + 4.5f, ay - 2.5f, ax, ay + 3.5f);
    g.setColour (Ink::ink);
    g.fillPath (tri);
}

juce::Font InkLook::getComboBoxFont (juce::ComboBox&) { return uiFont (13.0f); }

void InkLook::positionComboBoxText (juce::ComboBox& cb, juce::Label& l)
{
    l.setBounds (6, 1, cb.getWidth() - 24, cb.getHeight() - 2);
    l.setFont (getComboBoxFont (cb));
}

void InkLook::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (Ink::paper);
    g.setColour (Ink::ink.withAlpha (0.6f));
    g.drawRect (0, 0, w, h, 1);
}

juce::Font InkLook::getPopupMenuFont() { return uiFont (14.0f); }
juce::Font InkLook::getLabelFont (juce::Label& l) { return l.getFont(); }

void InkLook::drawLabel (juce::Graphics& g, juce::Label& l)
{
    if (l.isBeingEdited()) return;
    const bool inSlider = dynamic_cast<juce::Slider*> (l.getParentComponent()) != nullptr;
    g.setColour ((inSlider ? Ink::moss : l.findColour (juce::Label::textColourId)).withMultipliedAlpha (l.isEnabled() ? 1.0f : 0.5f));
    g.setFont (l.getFont());
    g.drawFittedText (l.getText(), l.getLocalBounds().reduced (2, 0), l.getJustificationType(), 1, 1.0f);
}

} // namespace enso
