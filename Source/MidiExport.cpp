#include "MidiExport.h"
#include "PluginProcessor.h"

namespace enso
{
juce::MidiFile buildPatternMidi (EnsoProcessor& p, int bars)
{
    constexpr int tpq = 960;
    const double barPpq = p.getBarPpq();
    const double total  = barPpq * juce::jmax (1, bars);
    const float  hand   = p.getHandwriting();
    const int    slot   = p.getCurrentSlot();

    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::textMetaEvent (3, "ENSO by trockenmoos"), 0);
    const int num = juce::jmax (1, (int) std::lround (barPpq));
    seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (num, 4), 0);

    for (int r = 0; r < kNumRings; ++r)
    {
        if (p.getRingInt (r, "mute") != 0) continue;
        const int steps = juce::jlimit (1, kMaxSteps, p.getRingInt (r, "steps"));
        const int rate  = p.getRingInt (r, "rate");
        const int rot   = p.getRingInt (r, "rot");
        const int dir   = p.getRingInt (r, "dir");
        const double len = stepLengthPpq (rate, steps, barPpq);

        StepHit hits[kMaxSteps];
        computeSteps (p.getStroke (slot, r), steps, hand, hits);

        for (long long k = 0; (double) k * len < total + len; ++k)
        {
            const auto& h = hits[strokeStep (headIndex (k, steps, dir), steps, rot)];
            if (! h.on) continue;
            double t = ((double) k + h.shift) * len;
            if (t < 0.0) t += total;          // an early first hit wraps to the loop end
            if (t >= total) continue;
            const int note = kVoiceNoteBase + r;
            const auto vel = (juce::uint8) juce::jlimit (1, 127, (int) std::lround (h.vel * 127.0f));
            const double on  = t * tpq;
            const double off = on + juce::jmax (30.0, len * tpq * 0.5);
            seq.addEvent (juce::MidiMessage::noteOn (10, note, vel), on);
            seq.addEvent (juce::MidiMessage::noteOff (10, note), juce::jmin (off, total * tpq - 1.0));
        }
    }
    seq.updateMatchedPairs();
    seq.sort();

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (tpq);
    mf.addTrack (seq);
    return mf;
}

bool writePatternMidi (EnsoProcessor& p, int bars, const juce::File& target)
{
    auto mf = buildPatternMidi (p, bars);
    target.deleteFile();
    juce::FileOutputStream out (target);
    if (! out.openedOk()) return false;
    return mf.writeTo (out);
}
} // namespace enso
