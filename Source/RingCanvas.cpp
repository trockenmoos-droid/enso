#include "RingCanvas.h"
#include "InkLook.h"
#include "BinaryData.h"
#include <cmath>
#include <vector>
#include <functional>

using namespace enso;

static constexpr float twoPi = juce::MathConstants<float>::twoPi;
static int undoGroupCounter = 0;

RingCanvas::RingCanvas (EnsoProcessor& p) : proc (p)
{
    vortex = juce::ImageCache::getFromMemory (BinaryData::vortex_png, BinaryData::vortex_pngSize);
    setOpaque (true);
    setRepaintsOnMouseActivity (false);
    ringDirty.fill (true);
    seenVersion.fill (0xffffffffu);
    refresh();
    startTimerHz (30);
}

RingCanvas::~RingCanvas() { stopTimer(); }

void RingCanvas::setSelectedRing (int r)
{
    r = juce::jlimit (0, kNumRings - 1, r);
    if (r == selectedRing) return;
    selectedRing = r;
    repaint();
}

// ---------------------------------------------------------------------------
juce::Point<float> RingCanvas::polar (float turn, float rad) const noexcept
{
    const float a = turn * twoPi;
    return { centre.x + rad * std::sin (a), centre.y - rad * std::cos (a) };
}

float RingCanvas::turnAt (juce::Point<float> p) const noexcept
{
    const auto d = p - centre;
    return wrapTurn (std::atan2 (d.x, -d.y) / twoPi);
}

int RingCanvas::ringAt (float dist) const noexcept
{
    if (dist > rOut + spacing * 0.75f || dist < rIn - spacing * 0.55f)
        return -1;
    return juce::jlimit (0, kNumRings - 1, (int) std::lround ((rOut - dist) / spacing));
}

float RingCanvas::rotTurn (int ring) const
{
    const int steps = juce::jmax (1, proc.getRingInt (ring, "steps"));
    return (float) posMod (proc.getRingInt (ring, "rot"), steps) / (float) steps;
}

float RingCanvas::strokeTurnFromDisplay (int ring, float displayTurn) const
{
    return wrapTurn (displayTurn + rotTurn (ring));
}

// ---------------------------------------------------------------------------
void RingCanvas::resized()
{
    const auto b = getLocalBounds().toFloat();
    centre  = b.getCentre();
    radius  = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    rOut    = radius * 0.90f;
    rIn     = radius * 0.27f;
    spacing = (rOut - rIn) / (float) (kNumRings - 1);
    maxWidth = spacing * 0.8f;
    renderBackground();
    ringDirty.fill (true);
}

void RingCanvas::renderBackground()
{
    const int w = juce::jmax (1, getWidth()), h = juce::jmax (1, getHeight());
    background = makePaperImage (w, h, 0x5eed1234u);
    juce::Graphics g (background);

    // the scanned brush vortex, very faint, behind everything
    if (vortex.isValid())
    {
        const float d = radius * 2.1f;
        g.setOpacity (0.075f);
        g.drawImage (vortex, juce::Rectangle<float> (d, d).withCentre (centre), juce::RectanglePlacement::stretchToFit);
        g.setOpacity (1.0f);
    }

    // pencil guide lines for every ring – hand-drawn, slightly off
    juce::Random rnd (99);
    for (int r = 0; r < kNumRings; ++r)
    {
        juce::Path p;
        const float rr = ringRadius (r);
        const float ph = rnd.nextFloat() * twoPi, amp = 0.6f + rnd.nextFloat() * 0.8f;
        for (int i = 0; i <= 180; ++i)
        {
            const float t = (float) i / 180.0f;
            const auto pt = polar (t, rr + amp * std::sin (t * twoPi * 3.0f + ph));
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        g.setColour (Ink::pencil.withAlpha (0.22f));
        g.strokePath (p, juce::PathStrokeType (0.7f));
    }
}

void RingCanvas::renderRing (int ring)
{
    ringDirty[(size_t) ring] = false;
    auto& img = ringImg[(size_t) ring];
    if (img.getWidth() != getWidth() || img.getHeight() != getHeight())
        img = juce::Image (juce::Image::ARGB, juce::jmax (1, getWidth()), juce::jmax (1, getHeight()), true);
    else
        img.clear (img.getBounds());

    const auto& s = strokes[(size_t) ring];
    if (s.isEmpty()) return;

    juce::Graphics g (img);
    const float rr   = ringRadius (ring);
    const float rot  = rotTurn (ring);
    const auto  seed = 0x1234u + (uint32_t) ring * 7919u;
    constexpr float thr = 0.015f;
    constexpr int bristles = 9;
    juce::Random spl ((juce::int64) seed);

    auto inkAt = [&] (int j) { return s.ink[(size_t) wrapIndex (j)]; };
    auto pos = [&] (float j, float offset)
    {
        const int   i = (int) std::floor (j);
        const float f = j - (float) i;
        const float wob = s.wobble[(size_t) wrapIndex (i)] * (1.0f - f) + s.wobble[(size_t) wrapIndex (i + 1)] * f;
        return polar (j / (float) kRes - rot, rr + wob * spacing * 0.28f + offset);
    };

    // find runs of ink (a gap = a pause)
    int start0 = -1;
    for (int j = 0; j < kRes; ++j) if (inkAt (j) < thr) { start0 = j; break; }
    struct Run { int from, len; };
    std::vector<Run> runs;
    if (start0 < 0) runs.push_back ({ 0, kRes + 1 });   // closed circle
    else
    {
        int j = start0;
        for (int k = 0; k < kRes; ++k, ++j)
        {
            if (inkAt (j) >= thr && inkAt (j - 1) < thr)
            {
                int len = 0;
                while (len < kRes && inkAt (j + len) >= thr) ++len;
                runs.push_back ({ j, len });
                j += len - 1; k += len - 1;
            }
        }
    }

    for (const auto& run : runs)
    {
        const bool closed = run.len > kRes;
        auto width = [&] (int k)
        {
            const int j = run.from + k;
            const float ink = inkAt (j);
            float w = (1.2f + ink * maxWidth) * (0.88f + 0.24f * inkNoise ((float) j * 0.3f, seed + 5));
            if (! closed)
            {
                const float edge = (float) juce::jmin (k, run.len - 1 - k);
                w *= 0.35f + 0.65f * juce::jmin (1.0f, edge / 4.0f);
            }
            return w;
        };

        // 1) soft bleed + wet core, each as one outline polygon (no seams)
        {
            const int n = closed ? kRes + 1 : run.len;
            auto outline = [&] (std::function<float (int)> halfW)
            {
                juce::Path p;
                for (int k = 0; k < n; ++k)
                {
                    const auto pt = pos ((float) (run.from + k), halfW (k));
                    if (k == 0) p.startNewSubPath (pt); else p.lineTo (pt);
                }
                for (int k = n - 1; k >= 0; --k)
                    p.lineTo (pos ((float) (run.from + k), -halfW (k)));
                p.closeSubPath();
                return p;
            };
            g.setColour (Ink::ink.withAlpha (0.05f));
            g.fillPath (outline ([&] (int k) { const float ink = inkAt (run.from + k);
                                               return ink > 0.55f ? width (juce::jmin (k, run.len - 1)) * 0.7f * juce::jmin (1.0f, (ink - 0.55f) / 0.15f) : 0.0f; }));
            g.setColour (Ink::ink.withAlpha (0.9f));
            g.fillPath (outline ([&] (int k) { const float ink = inkAt (run.from + k);
                                               if (ink < 0.3f) return 0.0f;
                                               const float core = 0.3f + 0.6f * juce::jmin (1.0f, (ink - 0.3f) / 0.6f);
                                               return width (juce::jmin (k, run.len - 1)) * core * 0.5f * juce::jmin (1.0f, (ink - 0.3f) / 0.08f); }));
        }

        // 2) bristles: the dry brush (kasure) breaks up where the pressure is low
        for (int b = 0; b < bristles; ++b)
        {
            juce::Path p;
            bool down = false;
            const float base = (float) b / (float) (bristles - 1) - 0.5f;
            float thick = 1.0f;
            const int n = closed ? kRes + 1 : run.len;
            for (int k = 0; k < n; ++k)
            {
                const int j = run.from + k;
                const float ink = inkAt (j);
                const float dry = juce::jlimit (0.04f, 0.85f, 1.0f - ink * 1.25f + 0.25f * std::abs (base));
                const float nz  = inkNoise ((float) j * 0.12f + (float) b * 7.3f, seed + (uint32_t) b * 131u);
                const float w   = width (juce::jmin (k, run.len - 1));
                thick = juce::jmax (0.8f, w / (float) bristles * 1.7f);
                if (nz > dry)
                {
                    const float wander = (inkNoise ((float) j * 0.05f, seed + 77u + (uint32_t) b) - 0.5f) * 0.9f;
                    const auto pt = pos ((float) j, base * w * 0.88f + wander);
                    if (! down) { p.startNewSubPath (pt); down = true; }
                    else p.lineTo (pt);
                }
                else down = false;
            }
            g.setColour (Ink::ink.withAlpha (0.78f + 0.12f * inkNoise ((float) b, seed)));
            g.strokePath (p, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // 3) where the brush lands: a few splashes
        if (! closed && inkAt (run.from) > 0.4f)
            for (int k = 0; k < 5; ++k)
            {
                if (spl.nextFloat() > 0.6f) continue;
                const auto pt = pos ((float) (run.from - 1 - spl.nextInt (5)), (spl.nextFloat() - 0.5f) * width (0) * 2.4f);
                const float d = 0.8f + spl.nextFloat() * 2.2f * inkAt (run.from);
                g.setColour (Ink::ink.withAlpha (0.55f + 0.35f * spl.nextFloat()));
                g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (pt));
            }
    }
}

// ---------------------------------------------------------------------------
void RingCanvas::refresh()
{
    bool needs = false;
    const int slot = proc.getCurrentSlot();
    const float hand = proc.getHandwriting();
    const bool handChanged = std::abs (hand - seenHand) > 1.0e-4f;
    seenHand = hand;
    if (slot != seenSlot) { seenSlot = slot; seenVersion.fill (0xffffffffu); needs = true; }

    for (int r = 0; r < kNumRings; ++r)
    {
        const uint32_t v = proc.getStrokeVersion (slot, r);
        const int steps  = juce::jlimit (1, kMaxSteps, proc.getRingInt (r, "steps"));
        const int rot    = proc.getRingInt (r, "rot");
        const bool strokeChanged = v != seenVersion[(size_t) r];
        if (strokeChanged)
        {
            strokes[(size_t) r] = proc.getStroke (slot, r);
            seenVersion[(size_t) r] = v;
        }
        if (strokeChanged || steps != seenSteps[(size_t) r] || rot != seenRot[(size_t) r] || handChanged)
        {
            if (strokeChanged || rot != seenRot[(size_t) r] || steps != seenSteps[(size_t) r])
                ringDirty[(size_t) r] = true;
            seenSteps[(size_t) r] = steps;
            seenRot[(size_t) r] = rot;
            computeSteps (strokes[(size_t) r], steps, hand, hits[(size_t) r].data());
            needs = true;
        }

        const uint32_t hc = proc.hitCount[r].load();
        if (hc != seenHits[(size_t) r])
        {
            seenHits[(size_t) r] = hc;
            flash[(size_t) r] = 0.4f + 0.6f * proc.lastHitVel[r].load();
        }
        if (flash[(size_t) r] > 0.01f) { flash[(size_t) r] *= 0.78f; needs = true; }
    }

    if (needs || proc.hostPlaying.load())
        repaint();
}

void RingCanvas::paint (juce::Graphics& g)
{
    if (background.isValid()) g.drawImageAt (background, 0, 0);
    else g.fillAll (Ink::paper);

    const bool playing = proc.hostPlaying.load();

    // aquarelle wash under the selected ring
    {
        const float rr = ringRadius (selectedRing);
        g.setColour (Ink::lichenPale.withAlpha (0.32f));
        g.drawEllipse (juce::Rectangle<float> (rr * 2.0f, rr * 2.0f).withCentre (centre), spacing * 0.92f);
    }
    if (hoverRing >= 0 && hoverRing != selectedRing && activeRing < 0)
    {
        const float rr = ringRadius (hoverRing);
        g.setColour (Ink::lichenPale.withAlpha (0.16f));
        g.drawEllipse (juce::Rectangle<float> (rr * 2.0f, rr * 2.0f).withCentre (centre), spacing * 0.92f);
    }

    for (int r = 0; r < kNumRings; ++r)
    {
        if (ringDirty[(size_t) r]) renderRing (r);
        const bool muted = proc.getRingInt (r, "mute") != 0;
        g.setOpacity (muted ? 0.28f : 1.0f);
        g.drawImageAt (ringImg[(size_t) r], 0, 0);
    }
    g.setOpacity (1.0f);

    // step ticks (pencil) + where each hit really lands (lichen dots)
    for (int r = 0; r < kNumRings; ++r)
    {
        const int steps = juce::jmax (1, seenSteps[(size_t) r]);
        const int rot   = posMod (seenRot[(size_t) r], steps);
        const float rr  = ringRadius (r);
        const bool show = gridMode || r == selectedRing;
        for (int k = 0; k < steps; ++k)
        {
            const float t = (float) k / (float) steps;
            const bool bar = k == 0;
            g.setColour ((bar ? Ink::moss : Ink::pencil).withAlpha (gridMode ? 0.75f : (show ? 0.5f : 0.22f)));
            g.drawLine (juce::Line<float> (polar (t, rr - spacing * 0.5f), polar (t, rr - spacing * (bar ? 0.2f : 0.34f))),
                        bar ? 1.4f : 0.8f);
        }
        if (show)
        {
            for (int k = 0; k < steps; ++k)
            {
                const auto& h = hits[(size_t) r][(size_t) k];
                if (! h.on) continue;
                const float t = ((float) (k - rot) + h.shift) / (float) steps;
                const float d = 2.6f + h.vel * 3.4f;
                g.setColour (Ink::moss.withAlpha (0.85f));
                g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (polar (t, rr + spacing * 0.5f)));
                g.setColour (Ink::lichen);
                g.fillEllipse (juce::Rectangle<float> (d - 1.6f, d - 1.6f).withCentre (polar (t, rr + spacing * 0.5f)));
            }
        }
    }

    // read heads
    for (int r = 0; r < kNumRings; ++r)
    {
        const float ht = proc.headTurn[r].load();
        if (ht < 0.0f) continue;
        const float rr = ringRadius (r);
        const auto pos = polar (ht, rr);
        const float f = flash[(size_t) r];
        if (f > 0.02f)
        {
            g.setColour (Ink::lichen.withAlpha (0.55f * f));
            const float d = spacing * (0.6f + 0.9f * f);
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (pos));
        }
        g.setColour (playing ? Ink::lichen : Ink::pencil.withAlpha (0.6f));
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (pos));
        g.setColour (Ink::moss.withAlpha (playing ? 0.9f : 0.4f));
        g.drawEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (pos), 1.0f);

        if (r == selectedRing)
        {
            g.setColour (Ink::lichen.withAlpha (playing ? 0.55f : 0.25f));
            g.drawLine (juce::Line<float> (polar (ht, rIn - spacing * 0.6f), polar (ht, rOut + spacing * 0.65f)), 1.2f);
        }
    }

    // centre: name of the selected voice, click to hear it
    {
        const float cr = rIn - spacing * 0.7f;
        auto area = juce::Rectangle<float> (cr * 2.0f, cr * 2.0f).withCentre (centre);
        g.setColour (Ink::moss);
        g.setFont (InkLook::uiFont (juce::jmax (11.0f, cr * 0.26f), true));
        g.drawFittedText (voiceNames()[selectedRing], area.toNearestInt().translated (0, -(int) (cr * 0.16f)), juce::Justification::centred, 1);
        g.setColour (Ink::pencil);
        g.setFont (InkLook::uiFont (juce::jmax (9.5f, cr * 0.15f)));
        g.drawFittedText (juce::String ("Ring ") + juce::String (selectedRing + 1) + juce::String (juce::CharPointer_UTF8 (" \xc2\xb7 Klick = h\xc3\xb6ren")),
                          area.toNearestInt().translated (0, (int) (cr * 0.2f)), juce::Justification::centred, 1);
    }
}

// ---------------------------------------------------------------------------
void RingCanvas::pushUndo (int ring)
{
    undoStack.push_back ({ proc.getCurrentSlot(), ring, proc.getStroke (proc.getCurrentSlot(), ring) });
    undoStack.back().slot |= (++undoGroupCounter) << 8;
    if (undoStack.size() > 64) undoStack.erase (undoStack.begin());
}

void RingCanvas::pushUndoAll()
{
    const int group = ++undoGroupCounter;
    for (int r = 0; r < kNumRings; ++r)
        undoStack.push_back ({ proc.getCurrentSlot() | (group << 8), r, proc.getStroke (proc.getCurrentSlot(), r) });
    while (undoStack.size() > 64) undoStack.erase (undoStack.begin());
}

void RingCanvas::undo()
{
    if (undoStack.empty()) return;
    const int group = undoStack.back().slot >> 8;
    while (! undoStack.empty() && (undoStack.back().slot >> 8) == group)
    {
        const auto item = undoStack.back();
        undoStack.pop_back();
        proc.setStroke (item.slot & 0xff, item.ring, item.stroke);
    }
}

void RingCanvas::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position;
    const float dist = p.getDistanceFrom (centre);

    if (dist < rIn - spacing * 0.55f)
    {
        proc.audition (selectedRing);
        flash[(size_t) selectedRing] = 1.0f;
        return;
    }

    const int ring = ringAt (dist);
    if (ring < 0) return;
    if (ring != selectedRing)
    {
        setSelectedRing (ring);
        if (onRingSelected) onRingSelected (ring);
    }

    const int slot  = proc.getCurrentSlot();
    const int steps = juce::jlimit (1, kMaxSteps, proc.getRingInt (ring, "steps"));
    const float st  = strokeTurnFromDisplay (ring, turnAt (p));

    if (gridMode && tool == Tool::Brush)
    {
        const int step = posMod ((long long) std::lround (st * (float) steps), steps);
        pushUndo (ring);
        const bool erase = e.mods.isPopupMenu() || stepInk (proc.getStroke (slot, ring), step, steps) > 0.06f;
        const float ink = inkAmount * (e.mods.isShiftDown() ? 0.45f : 1.0f);
        proc.editStroke (slot, ring, [&] (Stroke& s)
        {
            if (erase) clearStep (s, step, steps);
            else       setStepDab (s, step, steps, ink);
        });
        activeRing = -1;
        return;
    }

    pushUndo (ring);
    activeRing  = ring;
    erasingDrag = e.mods.isPopupMenu() || tool == Tool::Eraser;
    lastTurn    = st;
    lastTime    = e.eventTime.toMilliseconds();
    lastWob     = juce::jlimit (-1.0f, 1.0f, (dist - ringRadius (ring)) / (spacing * 0.5f));
    lastInk     = inkAmount * (e.mods.isShiftDown() ? 0.45f : 1.0f) * (e.isPressureValid() ? e.pressure : 1.0f);

    proc.editStroke (slot, ring, [&] (Stroke& s)
    {
        if (erasingDrag)              eraseArc (s, st, st, 0.012f);
        else if (tool == Tool::Smooth) smoothArc (s, st, st, 0.03f, 0.5f);
        else                          paintArc (s, st - 0.002f, st + 0.002f, lastInk, lastInk, lastWob, lastWob);
    });
}

void RingCanvas::mouseDrag (const juce::MouseEvent& e)
{
    if (activeRing < 0) return;
    const auto p = e.position;
    const float dist = p.getDistanceFrom (centre);
    const float st   = strokeTurnFromDisplay (activeRing, turnAt (p));
    const double now = (double) e.eventTime.toMilliseconds();
    const float dtMs = (float) juce::jmax (1.0, now - lastTime);

    float d = st - lastTurn;
    if (d > 0.5f) d -= 1.0f;
    if (d < -0.5f) d += 1.0f;
    const float speed = std::abs (d) * (float) kRes / dtMs;   // ink samples per ms

    const float wob = juce::jlimit (-1.0f, 1.0f, (dist - ringRadius (activeRing)) / (spacing * 0.5f));
    float target = inkAmount * juce::jlimit (0.22f, 1.0f, 1.12f - 0.38f * speed);
    if (e.mods.isShiftDown()) target *= 0.45f;
    if (e.isPressureValid()) target = inkAmount * juce::jlimit (0.08f, 1.0f, e.pressure);
    const float ink = lastInk + (target - lastInk) * 0.45f;

    const int slot = proc.getCurrentSlot();
    const float a0 = lastTurn, i0 = lastInk, w0 = lastWob;
    proc.editStroke (slot, activeRing, [&] (Stroke& s)
    {
        if (erasingDrag)               eraseArc (s, a0, st, 0.012f);
        else if (tool == Tool::Smooth) smoothArc (s, a0, st, 0.03f, 0.35f);
        else                           paintArc (s, a0, st, i0, ink, w0, wob);
    });

    lastTurn = st; lastInk = ink; lastWob = wob; lastTime = now;
}

void RingCanvas::mouseUp (const juce::MouseEvent&) { activeRing = -1; }

void RingCanvas::mouseMove (const juce::MouseEvent& e)
{
    const int r = ringAt (e.position.getDistanceFrom (centre));
    if (r != hoverRing) { hoverRing = r; repaint(); }
}

void RingCanvas::mouseExit (const juce::MouseEvent&)
{
    if (hoverRing != -1) { hoverRing = -1; repaint(); }
}

void RingCanvas::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int ring = ringAt (e.position.getDistanceFrom (centre));
    if (ring < 0) return;
    const int steps = juce::jlimit (1, kMaxSteps, proc.getRingInt (ring, "steps"));
    const int step  = posMod ((long long) std::lround (strokeTurnFromDisplay (ring, turnAt (e.position)) * (float) steps), steps);
    const float delta = (w.deltaY > 0 ? 1.0f : -1.0f) * 0.06f;
    proc.editStroke (proc.getCurrentSlot(), ring, [&] (Stroke& s) { scaleStepInk (s, step, steps, delta); });
}
