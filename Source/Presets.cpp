#include "Presets.h"
#include "PluginProcessor.h"
#include <cstring>

namespace enso
{
namespace
{
struct RingDef
{
    const char* pat = "";       // one char per step: X x o - (strong … ghost), '.' = rest
    int   rate = 2;             // index into rateNames()
    int   dir  = 0;
    int   rot  = 0;
    float pitch = 0.0f, decay = 0.5f, color = 0.5f, level = 0.0f, pan = 0.0f;
};

struct PresetDef
{
    const char* name;
    float hand, sat, comp, room, wobble;
    RingDef r[kNumRings];
};

// Rate indices: 0 1/32, 1 1/16T, 2 1/16, 3 1/8T, 4 1/8, 5 1/4, 6 Kreis=1 Takt, 7 Kreis=2 Takte
const PresetDef presets[] =
{
    { "Erster Strich", 30, 0.2f, 0.25f, 0.15f, 0.5f, {
        { "X.....x.X.....o." },
        { "....X.......X..-" },
        { "................" },
        { "..............o.", 2, 0, 0, 0, 0.45f },
        { "..o.....-.o....." },
        { "x.o.x.o.x.o.x.oo", 2, 0, 0, 0, 0.35f, 0.4f },
        { "X...............", 2, 0, 0, 0, 0.6f, 0.5f, -4.0f },
        { "................" } } },

    { "Zen-Garten", 55, 0.05f, 0.1f, 0.45f, 0.6f, {
        { "X.......o.......", 4 },
        { "........X.......", 4, 0, 0, -2, 0.7f, 0.2f, -3 },
        { "...o.......o..x.", 4, 0, 0, 0, 0.6f, 0.7f },
        { "x..o.",            6, 0, 0, 2, 0.5f, 0.6f },
        { "x.o..o.",          7, 0, 0, -3, 0.6f, 0.3f },
        { "o..-..o..-..",     6, 0, 0, 0, 0.4f, 0.1f },
        { "X...............", 5, 0, 0, -2, 0.9f, 0.3f, -3 },
        { "X..........o....", 4, 0, 0, 0, 0.8f, 0.5f } } },

    { "Tuschestein Shuffle", 45, 0.2f, 0.3f, 0.18f, 0.5f, {
        { "X.....X...X.x..." },
        { "....X..-....X..." },
        { "................" },
        { "................" },
        { "......o.......o." },
        { "x.ox.ox.ox.o",     1, 0, 0, 0, 0.35f, 0.75f },
        { "X...............", 2, 0, 0, 0, 0.5f, 0.5f, -5 },
        { "................" } } },

    { "Vier gegen Fuenf", 35, 0.15f, 0.25f, 0.25f, 0.5f, {
        { "X.o.",        6 },
        { ".X.X",        6, 0, 0, 0, 0.45f },
        { "x..o.",       6, 0, 0, 0, 0.5f, 0.6f },
        { "x.o.o..",     6, 0, 0, 0, 0.5f, 0.5f },
        { "xoo",         6 },
        { "xoxoxoxo",    6, 0, 0, 0, 0.3f, 0.5f },
        { "x........",   6, 0, 0, 0, 0.6f, 0.4f, -4 },
        { "X....o.....", 6, 0, 0, 0, 0.6f } } },

    { "Regen auf Papier", 80, 0.1f, 0.2f, 0.3f, 0.75f, {
        { "X.......X.......", 2, 0, 0, 0, 0.3f, 0.5f, -2 },
        { "....o.......o...", 2, 0, 0, 0, 0.5f, 0.9f, -3 },
        { "..o..-...o...-..", 2, 0, 0, 0, 0.5f, 0.8f },
        { ".o..o.-..o.o..-o", 2, 0, 0, 0, 0.4f, 0.8f },
        { "................" },
        { "xoxo-oxoxo-oxo-oxoxo-oxoxo-oxo-o", 0, 0, 0, 0, 0.25f, 0.6f },
        { "o...o...o...o...", 2, 0, 0, 0, 0.4f, 0.9f },
        { "X...............", 2, 0, 0, 0, 0.6f, 0.5f, -3 } } },

    { "Atelier bei Nacht", 40, 0.3f, 0.5f, 0.3f, 0.5f, {
        { "X..x..X...x.....", 2, 0, 0, -3, 0.75f, 0.4f },
        { "....X.......X...", 2, 0, 0, -5, 0.5f, 0.3f },
        { "...........o..o.", 2, 0, 0, -4, 0.55f, 0.4f },
        { "................" },
        { "-..-..-..-..-..-", 2, 0, 0, -2, 0.4f, 0.5f },
        { "..x...x...x...x.", 2, 0, 0, 0, 0.3f, 0.2f },
        { "X...............", 2, 0, 0, -2, 0.8f, 0.4f, -3 },
        { "........o.......", 2, 0, 0, -7, 0.6f, 0.5f, -2 } } },

    { "Trockener Pinsel", 60, 0.35f, 0.35f, 0.0f, 0.55f, {
        { "X..X..X...X..X..", 2, 0, 0, 0, 0.2f, 0.8f },
        { "....X..o....X.o.", 2, 0, 0, 0, 0.2f, 0.6f },
        { "................" },
        { "................" },
        { "x.ox.o.x.ox.o.x.", 2, 0, 0, 0, 0.3f, 0.7f },
        { "xxoxxoxxoxxoxxox", 2, 0, 0, 0, 0.1f, 0.9f },
        { "................" },
        { "................" } } },

    { "Pendel", 40, 0.15f, 0.25f, 0.2f, 0.5f, {
        { "X.....o...X....." },
        { "....X.......X..." },
        { "x.o...",    2, 2 },
        { "x.o..",     2, 1 },
        { "x..o.o.",   2, 2 },
        { "x-o-x-o-x-o-x-oo", 2, 0, 0, 0, 0.35f },
        { "................" },
        { "x........", 4, 1, 0, 0, 0.6f } } },

    { "Kalligraphie Breakbeat", 55, 0.3f, 0.45f, 0.15f, 0.55f, {
        { "X.........X.x...", 2, 0, 0, 0, 0.45f, 0.5f },
        { "....X..-.-..X..-", 2, 0, 0, 0, 0.45f, 0.55f },
        { "................" },
        { "..............-o" },
        { ".......o......o." },
        { "x.x.x.x.x.x.x.x.", 2, 0, 0, 0, 0.3f, 0.45f },
        { "X...............", 2, 0, 0, 0, 0.55f, 0.5f, -3 },
        { "................" } } },

    { "Sumi Techno", 20, 0.45f, 0.4f, 0.2f, 0.4f, {
        { "X...X...X...X...", 2, 0, 0, 0, 0.55f, 0.3f },
        { "....o.......o...", 2, 0, 0, 0, 0.45f, 0.8f, -2 },
        { "................" },
        { "................" },
        { "x..x..x.x..x..x.", 2, 0, 0, 0, 0.35f, 0.5f, -3 },
        { "..x...x...x...x.", 2, 0, 0, 0, 0.35f, 0.6f },
        { "..o...o...o...o.", 2, 0, 0, 0, 0.35f, 0.6f, -2 },
        { "X...............", 5, 0, 0, 0, 0.7f, 0.5f, -4 } } },

    { "Wasserschale", 65, 0.05f, 0.15f, 0.55f, 0.65f, {
        { "X...............", 4, 0, 0, -2, 0.6f, 0.2f, -5 },
        { "................" },
        { "x..o....o...",     3, 0, 0, 0, 0.7f, 0.8f },
        { "x.o..o.o..",       7, 0, 0, 0, 0.6f, 0.7f },
        { "................" },
        { "................" },
        { "X...............", 5, 0, 0, 0, 0.9f, 0.2f, -6 },
        { "X...o...",         4, 0, 0, 0, 0.9f, 0.6f } } },

    { "Leeres Blatt", 35, 0.15f, 0.2f, 0.15f, 0.5f, {
        { "................" }, { "................" }, { "................" }, { "................" },
        { "................" }, { "................" }, { "................" }, { "................" } } },
};

constexpr int kNumPresets = (int) (sizeof (presets) / sizeof (presets[0]));

// balance between the voices (added to the preset's level)
constexpr float baseLevel[kNumRings] = { 0.0f, -2.0f, -3.0f, -3.0f, -5.0f, -7.0f, -9.0f, -6.0f };
constexpr float basePan[kNumRings]   = { 0.0f, 0.05f, -0.35f, 0.35f, 0.25f, -0.2f, 0.15f, -0.1f };

float velOf (char ch)
{
    switch (ch)
    {
        case 'X': return 1.0f;
        case 'x': return 0.78f;
        case 'O': return 0.9f;
        case 'o': return 0.55f;
        case '-': return 0.3f;
        default:  return 0.0f;
    }
}

void setP (EnsoProcessor& p, const juce::String& id, float v)
{
    if (auto* prm = p.apvts.getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}
} // namespace

int numFactoryPresets() { return kNumPresets; }

juce::String factoryPresetName (int index)
{
    if (! juce::isPositiveAndBelow (index, kNumPresets)) return {};
    return juce::String (presets[index].name).replace ("Fuenf", juce::CharPointer_UTF8 ("F\xc3\xbc" "nf"));
}

void buildFactoryPreset (int index, EnsoProcessor& p)
{
    const auto& d = presets[juce::jlimit (0, kNumPresets - 1, index)];

    setP (p, ID::handwriting, d.hand);
    setP (p, ID::sat,  d.sat);
    setP (p, ID::comp, d.comp);
    setP (p, ID::room, d.room);
    setP (p, ID::out,  0.0f);

    float base[kNumRings][kMaxSteps] {};
    int   steps[kNumRings] {};

    for (int r = 0; r < kNumRings; ++r)
    {
        const auto& rd = d.r[r];
        steps[r] = juce::jlimit (1, kMaxSteps, (int) strlen (rd.pat));
        for (int s = 0; s < steps[r]; ++s) base[r][s] = velOf (rd.pat[s]);

        setP (p, ID::ring (r, "steps"), (float) steps[r]);
        setP (p, ID::ring (r, "rate"),  (float) rd.rate);
        setP (p, ID::ring (r, "rot"),   (float) rd.rot);
        setP (p, ID::ring (r, "dir"),   (float) rd.dir);
        setP (p, ID::ring (r, "mute"),  0.0f);
        setP (p, ID::voice (r, "pitch"), rd.pitch);
        setP (p, ID::voice (r, "decay"), rd.decay);
        setP (p, ID::voice (r, "color"), rd.color);
        setP (p, ID::voice (r, "level"), baseLevel[r] + rd.level);
        setP (p, ID::voice (r, "pan"),   juce::jlimit (-1.0f, 1.0f, basePan[r] + rd.pan));
    }

    // slot 1 = the preset itself, slots 2–8 = brush variations (each a little freer)
    for (int slot = 0; slot < kNumSlots; ++slot)
    {
        juce::Random rnd ((juce::int64) (index * 1000 + slot * 37 + 11));
        Pattern pat;
        for (int r = 0; r < kNumRings; ++r)
        {
            float v[kMaxSteps] {};
            bool ringUsed = false;
            for (int s = 0; s < steps[r]; ++s) ringUsed |= base[r][s] > 0.0f;

            for (int s = 0; s < steps[r]; ++s)
            {
                v[s] = base[r][s];
                if (slot == 0 || ! ringUsed) continue;
                if (v[s] > 0.0f)
                {
                    if (s != 0 && rnd.nextFloat() < 0.05f * (float) slot) v[s] = 0.0f;
                    else v[s] = juce::jlimit (0.1f, 1.0f, v[s] + (rnd.nextFloat() - 0.5f) * 0.1f * (float) slot);
                }
                else if (rnd.nextFloat() < 0.03f * (float) slot)
                {
                    v[s] = 0.25f + 0.35f * rnd.nextFloat();
                }
            }
            fromSteps (pat.rings[(size_t) r], steps[r], v, d.wobble, (uint32_t) (index * 131 + slot * 17 + r));
        }
        p.setPattern (slot, pat);
    }
    p.selectSlot (0);
}

} // namespace enso
