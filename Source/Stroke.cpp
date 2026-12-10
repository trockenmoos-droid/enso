#include "Stroke.h"
#include <cmath>
#include <algorithm>

namespace enso
{
bool Stroke::isEmpty() const noexcept
{
    for (auto v : ink)
        if (v > 0.02f) return false;
    return true;
}

int wrapIndex (int i) noexcept
{
    i %= kRes;
    return i < 0 ? i + kRes : i;
}

float wrapTurn (float a) noexcept
{
    a = a - std::floor (a);
    return a >= 1.0f ? 0.0f : a;
}

static float signedTurnDiff (float from, float to) noexcept
{
    float d = wrapTurn (to) - wrapTurn (from);
    if (d > 0.5f)   d -= 1.0f;
    if (d <= -0.5f) d += 1.0f;
    return d;
}

static float sampleAt (const std::array<float, kRes>& a, float pos) noexcept
{
    const float fl = std::floor (pos);
    const int   i  = (int) fl;
    const float t  = pos - fl;
    return a[(size_t) wrapIndex (i)] * (1.0f - t) + a[(size_t) wrapIndex (i + 1)] * t;
}

// ---------------------------------------------------------------------------
void computeSteps (const Stroke& s, int numSteps, float handwriting, StepHit* out) noexcept
{
    numSteps = juce::jlimit (1, kMaxSteps, numSteps);
    const float h       = juce::jlimit (0.0f, 1.0f, handwriting);
    const float perStep = (float) kRes / (float) numSteps;
    const float half    = std::max (1.5f, 0.32f * perStep);

    for (int st = 0; st < numSteps; ++st)
    {
        const float c  = (float) st * perStep;
        const int   i0 = (int) std::ceil (c - half);
        const int   i1 = (int) std::floor (c + half);

        float maxInk = 0.0f, sumInk = 0.0f, sumPos = 0.0f, sumWob = 0.0f;
        for (int i = i0; i <= i1; ++i)
        {
            const float v = s.ink[(size_t) wrapIndex (i)];
            maxInk  = std::max (maxInk, v);
            sumInk += v;
            sumPos += v * ((float) i - c);
            sumWob += v * s.wobble[(size_t) wrapIndex (i)];
        }

        StepHit hit;
        if (maxInk >= 0.06f && sumInk > 0.0f)
        {
            // where the ink "sits" inside the step window (thinning pulls it), in steps
            const float centroid = (sumPos / sumInk) / perStep;
            // hand drifting off the line
            const float wob      = sumWob / sumInk;
            // trembling: wobble slope across the window
            const float slope    = s.wobble[(size_t) wrapIndex (i1)] - s.wobble[(size_t) wrapIndex (i0)];

            const float raw = 0.85f * centroid + 0.30f * wob + 0.15f * slope;
            hit.shift = juce::jlimit (-0.45f, 0.45f, h * raw);

            const float inkAtOnset = sampleAt (s.ink, c + hit.shift * perStep);
            const float live       = std::max (inkAtOnset, 0.3f * maxInk);
            hit.vel = juce::jlimit (0.05f, 1.0f, maxInk + (live - maxInk) * h * 0.8f);
            hit.on  = true;
        }
        out[st] = hit;
    }
    for (int st = numSteps; st < kMaxSteps; ++st)
        out[st] = {};
}

// ---------------------------------------------------------------------------
void paintArc (Stroke& s, float a0, float a1, float ink0, float ink1, float wob0, float wob1)
{
    const float d = signedTurnDiff (a0, a1);
    const int   n = std::max (1, (int) std::ceil (std::abs (d) * (float) kRes) + 1);
    for (int k = 0; k <= n; ++k)
    {
        const float t   = (float) k / (float) n;
        const float a   = a0 + d * t;
        const int   idx = wrapIndex ((int) std::lround (a * (float) kRes));
        s.ink[(size_t) idx]    = juce::jlimit (0.0f, 1.0f, ink0 + (ink1 - ink0) * t);
        s.wobble[(size_t) idx] = juce::jlimit (-1.0f, 1.0f, wob0 + (wob1 - wob0) * t);
    }
}

template <typename Fn>
static void forArc (float a0, float a1, float halfWidthTurns, Fn&& fn)
{
    float d = signedTurnDiff (a0, a1);
    float from = a0, to = a0 + d;
    if (to < from) std::swap (from, to);
    from -= halfWidthTurns;
    to   += halfWidthTurns;
    const int i0 = (int) std::floor (from * (float) kRes);
    const int i1 = std::min (i0 + kRes - 1, (int) std::ceil (to * (float) kRes));
    for (int i = i0; i <= i1; ++i)
        fn (wrapIndex (i));
}

void eraseArc (Stroke& s, float a0, float a1, float halfWidthTurns)
{
    forArc (a0, a1, halfWidthTurns, [&] (int i) { s.ink[(size_t) i] = 0.0f; s.wobble[(size_t) i] = 0.0f; });
}

void smoothArc (Stroke& s, float a0, float a1, float halfWidthTurns, float amount)
{
    const Stroke src = s;
    forArc (a0, a1, halfWidthTurns, [&] (int i)
    {
        float sum = 0.0f, w = 0.0f;
        for (int k = -6; k <= 6; ++k)
        {
            const float g = 1.0f - std::abs ((float) k) / 7.0f;
            sum += src.ink[(size_t) wrapIndex (i + k)] * g;
            w   += g;
        }
        const float avg = sum / w;
        // keep gaps as gaps: smoothing evens the stroke, it does not fill pauses
        if (src.ink[(size_t) i] > 0.02f)
            s.ink[(size_t) i] = src.ink[(size_t) i] + (std::max (0.08f, avg) - src.ink[(size_t) i]) * amount;
        s.wobble[(size_t) i] = src.wobble[(size_t) i] * (1.0f - 0.6f * amount);
    });
}

// ---------------------------------------------------------------------------
void setStepDab (Stroke& s, int step, int numSteps, float ink)
{
    numSteps = juce::jlimit (1, kMaxSteps, numSteps);
    const float perStep = (float) kRes / (float) numSteps;
    const float c       = (float) step * perStep;
    const float win     = std::max (1.5f, 0.32f * perStep);
    const float outer   = std::max (win + 1.0f, 0.5f * perStep);
    const int   i0      = (int) std::ceil (c - outer);
    const int   i1      = std::min (i0 + kRes - 1, (int) std::floor (c + outer));
    for (int i = i0; i <= i1; ++i)
    {
        const float d = std::abs ((float) i - c);
        float v = ink;
        if (d > win)
            v = ink * (1.0f - 0.45f * (d - win) / (outer - win));
        const auto idx = (size_t) wrapIndex (i);
        if (d <= win || s.ink[idx] < v)
        {
            s.ink[idx] = juce::jlimit (0.0f, 1.0f, v);
            if (d <= win) s.wobble[idx] = 0.0f;
        }
    }
}

void clearStep (Stroke& s, int step, int numSteps)
{
    numSteps = juce::jlimit (1, kMaxSteps, numSteps);
    const float perStep = (float) kRes / (float) numSteps;
    const float c  = (float) step * perStep;
    const float hw = std::max (2.0f, 0.5f * perStep);
    const int i0 = (int) std::ceil (c - hw);
    const int i1 = std::min (i0 + kRes - 1, (int) std::floor (c + hw));
    for (int i = i0; i <= i1; ++i)
    {
        s.ink[(size_t) wrapIndex (i)]    = 0.0f;
        s.wobble[(size_t) wrapIndex (i)] = 0.0f;
    }
}

float stepInk (const Stroke& s, int step, int numSteps) noexcept
{
    numSteps = juce::jlimit (1, kMaxSteps, numSteps);
    const float perStep = (float) kRes / (float) numSteps;
    const float c    = (float) step * perStep;
    const float half = std::max (1.5f, 0.32f * perStep);
    float m = 0.0f;
    for (int i = (int) std::ceil (c - half); i <= (int) std::floor (c + half); ++i)
        m = std::max (m, s.ink[(size_t) wrapIndex (i)]);
    return m;
}

void scaleStepInk (Stroke& s, int step, int numSteps, float delta)
{
    numSteps = juce::jlimit (1, kMaxSteps, numSteps);
    const float perStep = (float) kRes / (float) numSteps;
    const float c  = (float) step * perStep;
    const float hw = std::max (2.0f, 0.5f * perStep);
    const int i0 = (int) std::ceil (c - hw);
    const int i1 = std::min (i0 + kRes - 1, (int) std::floor (c + hw));
    for (int i = i0; i <= i1; ++i)
    {
        auto& v = s.ink[(size_t) wrapIndex (i)];
        if (v > 0.02f)
            v = juce::jlimit (0.08f, 1.0f, v + delta);
    }
}

// ---------------------------------------------------------------------------
void fromSteps (Stroke& s, int numSteps, const float* velocities, float wobbleAmount, uint32_t seed)
{
    s.clear();
    numSteps = juce::jlimit (1, kMaxSteps, numSteps);
    for (int st = 0; st < numSteps; ++st)
        if (velocities[st] > 0.0f)
            setStepDab (s, st, numSteps, velocities[st]);

    if (wobbleAmount > 0.0f)
    {
        juce::Random r ((juce::int64) seed + 7919);
        float f[4], ph[4], am[4];
        for (int k = 0; k < 3; ++k)
        {
            f[k]  = (float) (1 + r.nextInt (5));
            ph[k] = r.nextFloat() * juce::MathConstants<float>::twoPi;
            am[k] = 0.25f + 0.35f * r.nextFloat();
        }
        f[3] = 18.0f + (float) r.nextInt (20); ph[3] = r.nextFloat() * 6.28f; am[3] = 0.12f;
        for (int i = 0; i < kRes; ++i)
        {
            const float a = (float) i / (float) kRes * juce::MathConstants<float>::twoPi;
            float w = 0.0f;
            for (int k = 0; k < 4; ++k) w += am[k] * std::sin (f[k] * a + ph[k]);
            s.wobble[(size_t) i] = juce::jlimit (-1.0f, 1.0f, w * wobbleAmount);
        }
    }
}

static int metricLevel (int step, int numSteps) noexcept
{
    auto isMultiple = [&] (int div)
    {
        const double pos = (double) step * div / (double) numSteps;
        return std::abs (pos - std::round (pos)) < 1.0e-6;
    };
    if (step == 0)       return 5;
    if (isMultiple (4))  return 4;
    if (isMultiple (8))  return 3;
    if (isMultiple (16)) return 2;
    return 1;
}

void randomEnso (Stroke& s, int numSteps, int role, juce::Random& r, float density)
{
    numSteps = juce::jlimit (1, kMaxSteps, numSteps);
    float vel[kMaxSteps] {};

    for (int st = 0; st < numSteps; ++st)
    {
        const int lvl = metricLevel (st, numSteps);
        const double pos = (double) st / (double) numSteps;
        const bool backbeat = std::abs (pos - 0.25) < 1e-6 || std::abs (pos - 0.75) < 1e-6;
        float p = 0.0f, v = 0.6f;

        switch (role)
        {
            case 0: // Tischplatte / kick
                p = lvl == 5 ? 1.0f : lvl == 4 ? 0.55f : lvl == 3 ? 0.3f : lvl == 2 ? 0.16f : 0.12f;
                v = lvl >= 4 ? 0.8f + 0.2f * r.nextFloat() : 0.45f + 0.3f * r.nextFloat();
                break;
            case 1: // Papier / snare
                p = backbeat ? 0.88f : lvl == 5 ? 0.02f : lvl == 4 ? 0.08f : lvl == 3 ? 0.12f : 0.14f;
                v = backbeat ? 0.85f + 0.15f * r.nextFloat() : 0.22f + 0.22f * r.nextFloat();
                break;
            case 2: case 3: // Tropfen / toms
                p = lvl == 2 ? 0.16f : lvl == 1 ? 0.14f : 0.07f;
                v = 0.4f + 0.5f * r.nextFloat();
                break;
            case 4: // Pinselstiel / rim
                p = lvl == 3 ? 0.35f : lvl == 2 ? 0.25f : lvl == 1 ? 0.22f : 0.12f;
                v = 0.4f + 0.45f * r.nextFloat();
                break;
            case 5: // Tuschestein / hat-shaker
                p = lvl >= 3 ? 0.85f : lvl == 2 ? 0.5f : 0.42f;
                v = lvl >= 3 ? 0.6f + 0.3f * r.nextFloat() : 0.3f + 0.3f * r.nextFloat();
                break;
            case 6: // Rascheln / noise
                p = lvl == 5 ? 0.6f : lvl == 4 ? 0.12f : 0.05f;
                v = 0.4f + 0.5f * r.nextFloat();
                break;
            default: // Wasserschale / bowl
                p = lvl == 5 ? 0.5f : 0.05f;
                v = 0.4f + 0.5f * r.nextFloat();
                break;
        }
        if (r.nextFloat() < p * juce::jlimit (0.0f, 2.0f, density))
            vel[st] = juce::jlimit (0.1f, 1.0f, v);
    }

    fromSteps (s, numSteps, vel, 0.45f + 0.45f * r.nextFloat(), (uint32_t) r.nextInt());

    // the Ensō hand: heavy where the brush lands, a little drier towards the end
    const int start = r.nextInt (kRes);
    for (int k = 0; k < kRes; ++k)
    {
        const auto idx = (size_t) wrapIndex (start + k);
        if (s.ink[idx] > 0.0f)
            s.ink[idx] = juce::jlimit (0.06f, 1.0f, s.ink[idx] * (1.0f - 0.18f * (float) k / (float) kRes));
    }
}

// ---------------------------------------------------------------------------
juce::String strokeToString (const Stroke& s)
{
    juce::MemoryBlock mb ((size_t) kRes * 2);
    auto* d = static_cast<uint8_t*> (mb.getData());
    for (int i = 0; i < kRes; ++i)
    {
        d[i]        = (uint8_t) juce::jlimit (0, 255, (int) std::lround (s.ink[(size_t) i] * 255.0f));
        d[kRes + i] = (uint8_t) juce::jlimit (0, 255, (int) std::lround ((s.wobble[(size_t) i] + 1.0f) * 127.5f));
    }
    return mb.toBase64Encoding();
}

bool strokeFromString (Stroke& s, const juce::String& str)
{
    juce::MemoryBlock mb;
    if (! mb.fromBase64Encoding (str) || mb.getSize() < (size_t) kRes * 2)
        return false;
    auto* d = static_cast<const uint8_t*> (mb.getData());
    for (int i = 0; i < kRes; ++i)
    {
        s.ink[(size_t) i]    = (float) d[i] / 255.0f;
        s.wobble[(size_t) i] = juce::jlimit (-1.0f, 1.0f, (float) d[kRes + i] / 127.5f - 1.0f);
    }
    return true;
}

} // namespace enso
