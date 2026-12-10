#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

class EnsoProcessor;

namespace enso
{
/** Renders the current pattern (with the current Handschrift) as a MIDI file:
    voices on notes C1–G1 (36–43), 960 ticks per quarter. */
juce::MidiFile buildPatternMidi (EnsoProcessor& p, int bars);
bool writePatternMidi (EnsoProcessor& p, int bars, const juce::File& target);
}
