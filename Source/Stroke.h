#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <cstdint>

namespace enso
{
constexpr int kNumRings = 8;
constexpr int kRes      = 512;   // ink samples around one ring
constexpr int kMaxSteps = 32;
constexpr int kNumSlots = 8;

/** One brush stroke around a ring.
    ink    : 0..1 per sample (brush pressure / thickness; 0 = paper, i.e. a gap)
    wobble : -1..1 per sample (radial drift of the hand away from the ring line)
    Angle convention: sample i sits at i / kRes turns, 0 = 12 o'clock, clockwise. */
struct Stroke
{
    std::array<float, kRes> ink {};
    std::array<float, kRes> wobble {};

    void clear() noexcept { ink.fill (0.0f); wobble.fill (0.0f); }
    bool isEmpty() const noexcept;
};

struct Pattern
{
    std::array<Stroke, kNumRings> rings;
};

/** What a ring plays on one step after reading the stroke. */
struct StepHit
{
    bool  on    = false;
    float vel   = 0.0f;   // 0..1
    float shift = 0.0f;   // timing offset in steps, -0.45..+0.45 (negative = early)
};

/** Reads the stroke as a step sequence.
    handwriting 0..1: 0 = exact grid and drawn thickness only,
                      1 = wobble, thinning and ink centre fully shape timing + dynamics. */
void computeSteps (const Stroke& s, int numSteps, float handwriting, StepHit* out) noexcept;

int   wrapIndex (int i) noexcept;
float wrapTurn (float a) noexcept;

// ---- editing --------------------------------------------------------------
/** Paints from angle a0 to a1 (turns, shortest way round), interpolating ink and wobble. */
void paintArc  (Stroke&, float a0, float a1, float ink0, float ink1, float wob0, float wob1);
void eraseArc  (Stroke&, float a0, float a1, float halfWidthTurns);
void smoothArc (Stroke&, float a0, float a1, float halfWidthTurns, float amount);

/** Grid helpers: a clean brush dab centred on a step. */
void  setStepDab (Stroke&, int step, int numSteps, float ink);
void  clearStep  (Stroke&, int step, int numSteps);
float stepInk    (const Stroke&, int step, int numSteps) noexcept;
void  scaleStepInk (Stroke&, int step, int numSteps, float delta);

/** Builds a brush stroke from step velocities (0 = rest). wobbleAmount 0..1 adds a living hand. */
void fromSteps (Stroke&, int numSteps, const float* velocities, float wobbleAmount, uint32_t seed);

/** "Zufalls-Ensō": a new stroke for one ring. role = voice index (0 kick … 7 bowl). */
void randomEnso (Stroke&, int numSteps, int role, juce::Random&, float density = 1.0f);

// ---- serialisation (8-bit quantised, base64) ------------------------------
juce::String strokeToString (const Stroke&);
bool strokeFromString (Stroke&, const juce::String&);

} // namespace enso
