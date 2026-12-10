#include "Voices.h"

namespace enso
{
static constexpr float twoPi = 6.283185307179586f;

void Mode::set (float freq, float tau, float sr) noexcept
{
    freq = juce::jlimit (10.0f, sr * 0.45f, freq);
    const float w = twoPi * freq / sr;
    const float r = std::exp (-1.0f / std::max (1.0e-4f, tau * sr));
    a1 = 2.0f * r * std::cos (w);
    a2 = -r * r;
    b0 = std::sin (w);   // impulse of 1 -> sine of amplitude ~1
}

void Svf::set (float freq, float q, float sr) noexcept
{
    freq = juce::jlimit (20.0f, sr * 0.45f, freq);
    g  = std::tan (juce::MathConstants<float>::pi * freq / sr);
    k  = 1.0f / std::max (0.05f, q);
    a1 = 1.0f / (1.0f + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
}

void Svf::process (float x) noexcept
{
    const float v3 = x - ic2;
    const float v1 = a1 * ic1 + a2 * v3;
    const float v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2.0f * v1 - ic1;
    ic2 = 2.0f * v2 - ic2;
    lp = v2; bp = v1; hp = x - k * v1 - v2;
}

// ---------------------------------------------------------------------------
void DrumVoice::trigger (int newType, float velocity, const VoiceParams& p) noexcept
{
    type   = newType;
    active = true;
    t = 0;
    fadeLeft = fadeLen = 0;
    c   = juce::jlimit (0.0f, 1.0f, p.color);
    dec = juce::jlimit (0.0f, 1.0f, p.decay);
    const float vel = juce::jlimit (0.0f, 1.0f, velocity);
    amp = std::pow (vel, 1.35f);
    const float tune = std::pow (2.0f, p.pitch / 12.0f);
    rng = rng * 1664525u + 1013904223u + (uint32_t) (vel * 1000.0f);

    phase = 0; hpState = lpState = 0; grain = 0;
    att = 0; attInc = 1.0f / std::max (1.0f, 0.0008f * sr);
    for (auto& m : modes) m.reset();
    f1.reset(); f2.reset();
    numModes = 0;
    float longest = 0.2f;

    auto addMode = [&] (float f, float tau, float w)
    {
        if (numModes < 5 && f < sr * 0.45f)
        {
            modes[numModes].set (f, tau, sr);
            modeW[numModes] = w;
            ++numModes;
            longest = std::max (longest, tau);
        }
    };

    switch (type)
    {
        case 0: // Tischplatte – flat of the hand on a heavy table
        {
            f0 = 50.0f * tune;
            const float tau = 0.08f + dec * 0.6f;
            env1 = 1; env1c = coef (tau, sr);
            pEnv = 1; pEnvc = coef (0.025f, sr);
            env2 = 1; env2c = coef (0.003f, sr);          // knock noise
            f1.set (1100.0f * std::sqrt (tune), 1.8f, sr);
            const float wt = 0.6f + dec;
            addMode (170.0f * std::sqrt (tune), 0.06f * wt, 1.0f);
            addMode (395.0f * std::sqrt (tune), 0.04f * wt, 0.7f);
            addMode (860.0f * std::sqrt (tune), 0.025f * wt, 0.5f);
            longest = std::max (longest, tau);
            break;
        }
        case 1: // gespanntes Papier – stretched paper
        {
            f0 = 180.0f * tune;
            pEnv = 1; pEnvc = coef (0.012f, sr);
            env1 = 1; env1c = coef (0.07f + dec * 0.15f, sr);   // membrane
            const float ntau = 0.09f + dec * 0.35f;
            env2 = 1; env2c = coef (ntau, sr);                 // paper noise
            f1.set ((1800.0f + c * 4500.0f) * std::sqrt (tune), 0.7f, sr);
            f2.set (3200.0f, 0.7f, sr);                         // crackle high-pass
            rate = 900.0f + c * 2600.0f;
            longest = std::max (longest, ntau);
            break;
        }
        case 2: case 3: // Wassertropfen im Topf
        {
            f0 = (type == 2 ? 140.0f : 235.0f) * tune;
            const float tau = 0.08f + dec * 0.35f;
            env1 = 1; env1c = coef (tau, sr);
            pEnv = 1; pEnvc = coef (0.05f, sr);                // chirp (rising)
            att = 0; attInc = 1.0f / std::max (1.0f, 0.002f * sr);
            env2 = 1; env2c = coef (0.0008f, sr);              // plip
            const float pot  = f0 * 2.9f;
            const float ptau = 0.25f + dec * 1.2f;
            const float r[5] = { 1.0f, 1.47f, 2.09f, 2.56f, 3.91f };
            const float w[5] = { 0.5f, 0.4f, 0.3f, 0.25f, 0.15f };
            const float s[5] = { 1.0f, 0.8f, 0.6f, 0.5f, 0.35f };
            for (int i = 0; i < 5; ++i) addMode (pot * r[i], ptau * s[i], w[i] * c * 0.55f);
            longest = std::max (longest, tau);
            break;
        }
        case 4: // Pinselstiel auf Holz – brush handle on wood
        {
            const float base = (0.03f + dec * 0.15f) * (1.2f - 0.6f * c);
            const float f = 1650.0f * tune;
            addMode (f,         base,        1.0f);
            addMode (f * 2.32f, base * 0.6f, 0.35f + 0.4f * c);
            addMode (f * 3.9f,  base * 0.4f, 0.15f + 0.3f * c);
            env2 = 1; env2c = coef (0.0006f, sr);
            break;
        }
        case 5: // Tuschestein am Reibstein – grinding the ink stick
        {
            att = 0; attInc = 1.0f / std::max (1.0f, 0.004f * sr);
            const float tau = 0.03f + dec * 0.35f;
            env1 = 1; env1c = coef (tau, sr);
            f1.set ((4200.0f + c * 2500.0f) * tune, 0.6f, sr);
            f2.set (7600.0f * tune, 1.2f, sr);
            grainc = coef (0.0006f, sr);
            rate = 400.0f + c * 1800.0f;
            longest = std::max (longest, tau);
            break;
        }
        case 6: // Papierrascheln – paper rustle
        {
            const float ctau = 0.08f + dec * 0.6f;
            env1 = 1; env1c = coef (ctau, sr);                 // crinkle density
            const float wtau = 0.2f + dec * 1.8f;
            env2 = 1; env2c = coef (wtau, sr);                 // wash
            f1.set (3500.0f * tune, 1.4f, sr);
            f2.set (7500.0f * tune, 0.9f, sr);
            rate = 600.0f + c * 5200.0f;
            longest = std::max (ctau, wtau);
            break;
        }
        default: // Wasserschale – struck water bowl
        {
            f0 = 480.0f * tune;
            const float tau = 0.8f + dec * 4.0f;
            addMode (f0,           tau,         0.6f);
            addMode (f0 * 1.0035f, tau,         0.6f);
            addMode (f0 * 2.71f,   tau * 0.6f,  0.35f * (0.4f + c));
            addMode (f0 * 5.15f,   tau * 0.35f, 0.05f + 0.2f * c);
            addMode (f0 * 8.4f,    tau * 0.2f,  0.12f * c);
            env2 = 1; env2c = coef (0.0015f, sr);              // mallet
            f1.set (800.0f + c * 5000.0f, 0.5f, sr);
            break;
        }
    }
    life = (int) (sr * (longest * 7.0f + 0.05f));
}

float DrumVoice::process() noexcept
{
    if (! active)
        return 0.0f;

    const float invSr = 1.0f / sr;
    float out = 0.0f;
    const float impulse = (t == 0) ? 1.0f : 0.0f;
    att = std::min (1.0f, att + attInc);

    switch (type)
    {
        case 0:
        {
            const float freq = f0 * (1.0f + 2.2f * pEnv);
            pEnv *= pEnvc;
            phase += freq * invSr; if (phase >= 1.0f) phase -= 1.0f;
            const float body = std::sin (twoPi * phase) * env1 * att;
            env1 *= env1c;
            f1.process (noise() * env2);
            env2 *= env2c;
            float m = 0.0f;
            for (int i = 0; i < numModes; ++i) m += modes[i].process (impulse) * modeW[i];
            const float knock = m * 0.5f + f1.bp * 1.6f;
            out = std::tanh (1.3f * (body * (1.0f - 0.45f * c) + knock * (0.15f + 0.85f * c)));
            break;
        }
        case 1:
        {
            const float freq = f0 * (1.0f + 0.5f * pEnv);
            pEnv *= pEnvc;
            phase += freq * invSr; if (phase >= 1.0f) phase -= 1.0f;
            const float mem = std::sin (twoPi * phase) * env1 * att;
            env1 *= env1c;
            f1.process (noise());
            const float nz = f1.bp * env2 * 1.4f;
            float crack = 0.0f;
            if (noise01() < rate * env2 * invSr)
                crack = noise() * 1.6f;
            f2.process (crack);
            env2 *= env2c;
            out = mem * 0.55f + nz * 0.9f + f2.hp * (0.25f + 0.6f * c);
            break;
        }
        case 2: case 3:
        {
            const float freq = f0 * (1.0f + 0.75f * (1.0f - pEnv));
            pEnv *= pEnvc;
            phase += freq * invSr; if (phase >= 1.0f) phase -= 1.0f;
            const float bubble = std::sin (twoPi * phase) * env1 * att;
            env1 *= env1c;
            const float plip = noise() * env2;
            env2 *= env2c;
            float pot = 0.0f;
            for (int i = 0; i < numModes; ++i) pot += modes[i].process (impulse + plip * 0.2f) * modeW[i];
            hpState += 0.25f * (plip - hpState);
            out = bubble + pot + (plip - hpState) * 0.25f;
            break;
        }
        case 4:
        {
            const float click = noise() * env2;
            env2 *= env2c;
            float m = 0.0f;
            for (int i = 0; i < numModes; ++i) m += modes[i].process (impulse + click * 0.05f) * modeW[i];
            hpState += 0.3f * (click - hpState);
            out = m * 0.9f + (click - hpState) * 0.4f * (0.3f + c);
            break;
        }
        case 5:
        {
            const float n = noise();
            f1.process (n);
            f2.process (n);
            grain *= grainc;
            if (noise01() < rate * invSr)
                grain = std::max (grain, 0.3f + 0.7f * noise01());
            const float am = (1.0f - 0.8f * c) + 0.8f * c * grain * 2.2f;
            out = (f1.hp * 0.6f + f2.bp * 0.7f) * am * env1 * att;
            env1 *= env1c;
            break;
        }
        case 6:
        {
            float imp = 0.0f;
            if (noise01() < rate * env1 * invSr)
                imp = noise() * 2.0f;
            env1 *= env1c;
            f1.process (imp);
            f2.process (imp + noise() * env2 * (0.15f + 0.45f * (1.0f - c)));
            hpState += 0.55f * (f2.bp - hpState);
            out = f1.bp * 0.7f + f2.bp * 0.8f + (f2.bp - hpState) * 0.3f;
            env2 *= env2c;
            break;
        }
        default:
        {
            f1.process (noise() * env2);
            env2 *= env2c;
            const float strike = impulse + f1.lp * 0.4f;
            float m = 0.0f;
            for (int i = 0; i < numModes; ++i) m += modes[i].process (strike) * modeW[i];
            out = m * 0.8f;
            break;
        }
    }

    static constexpr float typeGain[8] = { 0.55f, 0.5f, 0.42f, 0.4f, 0.42f, 0.55f, 0.85f, 0.22f };
    out *= amp * typeGain[type & 7];

    if (fadeLen > 0)
    {
        out *= (float) fadeLeft / (float) fadeLen;
        if (--fadeLeft <= 0) active = false;
    }
    if (++t > life)
        active = false;

    return out;
}

} // namespace enso
