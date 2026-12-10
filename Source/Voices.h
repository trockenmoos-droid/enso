#pragma once

#include <juce_core/juce_core.h>
#include <cstdint>
#include <cmath>
#include <algorithm>

namespace enso
{
inline const juce::StringArray& voiceNames()
{
    static const juce::StringArray n { "Tischplatte", "Papier", "Tropfen tief", "Tropfen hoch",
                                       "Pinselstiel", "Tuschestein", "Rascheln", "Wasserschale" };
    return n;
}

inline const juce::StringArray& voiceRoles()
{
    static const juce::StringArray n { "Kick", "Snare", "Tom tief", "Tom hoch",
                                       "Rim / Clave", "Shaker / Hi-Hat", "Becken / Noise", "Schale" };
    return n;
}

struct VoiceParams
{
    float pitch = 0.0f;   // semitones
    float decay = 0.5f;   // 0..1
    float color = 0.5f;   // 0..1 ("Material")
};

/** Simple two-pole resonator (one struck mode). */
struct Mode
{
    float a1 = 0, a2 = 0, b0 = 0, y1 = 0, y2 = 0;
    void set (float freq, float tau, float sr) noexcept;
    float process (float x) noexcept
    {
        const float y = b0 * x + a1 * y1 + a2 * y2;
        y2 = y1; y1 = y;
        return y;
    }
    void reset() noexcept { y1 = y2 = 0; }
};

/** Topology-preserving state variable filter. */
struct Svf
{
    float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
    float lp = 0, bp = 0, hp = 0;
    void set (float freq, float q, float sr) noexcept;
    void process (float x) noexcept;
    void reset() noexcept { ic1 = ic2 = 0; }
};

/** One synthetic "atelier" percussion voice. All sounds are generated, no samples. */
class DrumVoice
{
public:
    void prepare (double sampleRate) noexcept { sr = (float) sampleRate; }
    void trigger (int type, float velocity, const VoiceParams& p) noexcept;
    void choke() noexcept { if (active) fadeLeft = fadeLen = (int) (0.018f * sr); }
    bool isActive() const noexcept { return active; }
    float process() noexcept;

private:
    float noise() noexcept
    {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        return (float) (int32_t) rng * (1.0f / 2147483648.0f);
    }
    float noise01() noexcept { return 0.5f * (noise() + 1.0f); }
    static float coef (float tau, float sr) noexcept { return std::exp (-1.0f / std::max (1.0e-5f, tau * sr)); }

    float sr = 44100.0f;
    bool  active = false;
    int   type = 0;
    int   t = 0, life = 0;
    int   fadeLeft = 0, fadeLen = 0;
    float amp = 1.0f, c = 0.5f, dec = 0.5f;
    uint32_t rng = 0x9e3779b9u;

    float f0 = 100, phase = 0;
    float env1 = 0, env1c = 0, env2 = 0, env2c = 0, env3 = 0, env3c = 0;
    float pEnv = 0, pEnvc = 0;
    float att = 1, attInc = 1;
    float grain = 0, grainc = 0, rate = 0;
    float hpState = 0, lpState = 0;

    Mode modes[5];
    float modeW[5] {};
    int   numModes = 0;
    Svf   f1, f2;
};

/** Two alternating instances per ring so a retrigger can fade the previous hit. */
struct VoiceSlot
{
    DrumVoice v[2];
    int next = 0;
    void prepare (double sr) noexcept { v[0].prepare (sr); v[1].prepare (sr); }
    void trigger (int type, float vel, const VoiceParams& p) noexcept
    {
        v[1 - next].choke();
        v[next].trigger (type, vel, p);
        next = 1 - next;
    }
    float process() noexcept { return v[0].process() + v[1].process(); }
};

} // namespace enso
