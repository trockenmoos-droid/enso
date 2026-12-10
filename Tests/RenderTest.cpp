// Offline check: renders every factory preset through a fake host transport,
// writes WAVs, checks levels, state round trip, MIDI export, multi-out and a GUI snapshot.
#include <juce_audio_utils/juce_audio_utils.h>
#include <cmath>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/Presets.h"
#include "../Source/MidiExport.h"

struct FakeHead : juce::AudioPlayHead
{
    double ppq = 0.0, bpm = 120.0;
    bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setIsPlaying (playing);
        p.setPpqPosition (ppq);
        p.setBpm (bpm);
        p.setTimeSignature (TimeSignature { 4, 4 });
        return p;
    }
};

static void render (EnsoProcessor& proc, FakeHead& head, juce::AudioBuffer<float>& out, double sr, int block)
{
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> tmp (proc.getTotalNumOutputChannels(), block);
    for (int pos = 0; pos < out.getNumSamples(); pos += block)
    {
        const int n = juce::jmin (block, out.getNumSamples() - pos);
        tmp.setSize (tmp.getNumChannels(), n, false, false, true);
        midi.clear();
        proc.processBlock (tmp, midi);
        for (int c = 0; c < juce::jmin (out.getNumChannels(), tmp.getNumChannels()); ++c)
            out.copyFrom (c, pos, tmp, c, 0, n);
        head.ppq += n / (sr * 60.0 / head.bpm);
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    outDir.createDirectory();

    const double sr = 48000.0;
    const int block = 480;
    int failures = 0;

    EnsoProcessor proc;
    FakeHead head;
    proc.setPlayHead (&head);
    proc.setRateAndBufferSizeDetails (sr, block);
    proc.prepareToPlay (sr, block);

    juce::WavAudioFormat wav;
    for (int i = 0; i < enso::numFactoryPresets(); ++i)
    {
        proc.applyFactoryPreset (i);
        head.ppq = 0.0;
        juce::AudioBuffer<float> buf (2, (int) (sr * 8.0));   // 4 bars at 120 bpm
        buf.clear();
        render (proc, head, buf, sr, block);

        const float peak = buf.getMagnitude (0, buf.getNumSamples());
        const float rms  = buf.getRMSLevel (0, 0, buf.getNumSamples());
        bool nan = false;
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < buf.getNumSamples(); ++s)
                if (! std::isfinite (buf.getSample (c, s))) nan = true;

        std::printf ("%-26s peak %6.3f  rms %6.4f %s\n", enso::factoryPresetName (i).toRawUTF8(), peak, rms, nan ? "NaN!" : "");
        const bool empty = enso::factoryPresetName (i).startsWith ("Leeres");
        if (nan || peak > 2.0f || (! empty && rms < 0.003f)) { ++failures; std::printf ("   ^ FAIL\n"); }

        auto f = outDir.getChildFile ("preset_" + juce::String (i + 1).paddedLeft ('0', 2) + ".wav");
        f.deleteFile();
        if (auto os = std::unique_ptr<juce::OutputStream> (f.createOutputStream().release()))
            if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0)))
            {
                os.release();
                w->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples());
            }
    }

    // individual voices (audition via MIDI notes, transport stopped)
    head.playing = false;
    proc.applyFactoryPreset (0);
    for (int r = 0; r < enso::kNumRings; ++r)
    {
        juce::AudioBuffer<float> buf (2, (int) sr);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (10, enso::kVoiceNoteBase + r, (juce::uint8) 110), 10);
        for (int pos = 0; pos < buf.getNumSamples(); pos += block)
        {
            juce::AudioBuffer<float> tmp (2, block);
            proc.processBlock (tmp, midi);
            midi.clear();
            for (int c = 0; c < 2; ++c) buf.copyFrom (c, pos, tmp, c, 0, block);
        }
        const float peak = buf.getMagnitude (0, buf.getNumSamples());
        std::printf ("voice %d %-14s peak %6.3f\n", r + 1, enso::voiceNames()[r].toRawUTF8(), peak);
        if (peak < 0.01f || peak > 2.0f) { ++failures; std::printf ("   ^ FAIL\n"); }
        auto f = outDir.getChildFile ("voice_" + juce::String (r + 1) + ".wav");
        f.deleteFile();
        if (auto os = std::unique_ptr<juce::OutputStream> (f.createOutputStream().release()))
            if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0)))
            {
                os.release();
                w->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples());
            }
    }
    head.playing = true;

    // handwriting changes timing: compare onset spread at 0 and 100
    {
        enso::Stroke s;
        float v[16] {};
        for (int k = 0; k < 16; k += 2) v[k] = 0.8f;
        enso::fromSteps (s, 16, v, 0.8f, 42);
        enso::StepHit h0[enso::kMaxSteps], h1[enso::kMaxSteps];
        enso::computeSteps (s, 16, 0.0f, h0);
        enso::computeSteps (s, 16, 1.0f, h1);
        float maxShift0 = 0, maxShift1 = 0; int on = 0;
        for (int k = 0; k < 16; ++k) { maxShift0 = std::max (maxShift0, std::abs (h0[k].shift)); maxShift1 = std::max (maxShift1, std::abs (h1[k].shift)); on += h0[k].on; }
        std::printf ("handwriting: hits %d, max shift @0 = %.3f, @100 = %.3f steps\n", on, maxShift0, maxShift1);
        if (on != 8 || maxShift0 > 1e-6f || maxShift1 < 0.02f) { ++failures; std::printf ("   ^ FAIL\n"); }
    }

    // state round trip
    {
        proc.applyFactoryPreset (4);
        proc.randomiseRing (3);
        juce::MemoryBlock mb;
        proc.getStateInformation (mb);
        const auto before = proc.getStroke (0, 3);
        proc.applyFactoryPreset (11);
        proc.setStateInformation (mb.getData(), (int) mb.getSize());
        const auto after = proc.getStroke (0, 3);
        float diff = 0;
        for (int i = 0; i < enso::kRes; ++i) diff = std::max (diff, std::abs (before.ink[(size_t) i] - after.ink[(size_t) i]));
        const int steps = proc.getRingInt (0, "steps");
        std::printf ("state: %d bytes, max ink diff %.4f, ring1 steps %d\n", (int) mb.getSize(), diff, steps);
        if (diff > 0.01f || mb.getSize() > 200000) { ++failures; std::printf ("   ^ FAIL\n"); }
    }

    // MIDI export
    {
        proc.applyFactoryPreset (0);
        auto mf = enso::buildPatternMidi (proc, 4);
        int notes = 0;
        for (auto* e : *mf.getTrack (0)) if (e->message.isNoteOn()) ++notes;
        std::printf ("midi export: %d notes in 4 bars\n", notes);
        if (notes < 20) { ++failures; std::printf ("   ^ FAIL\n"); }
        enso::writePatternMidi (proc, 4, outDir.getChildFile ("export.mid"));
    }

    // all individual outputs enabled
    {
        auto layout = proc.getBusesLayout();
        for (int i = 1; i < layout.outputBuses.size(); ++i) layout.outputBuses.getReference (i) = juce::AudioChannelSet::stereo();
        const bool ok = proc.setBusesLayout (layout);
        proc.prepareToPlay (sr, block);
        proc.applyFactoryPreset (0);
        head.ppq = 0.0;
        juce::AudioBuffer<float> buf (proc.getTotalNumOutputChannels(), (int) sr * 2);
        render (proc, head, buf, sr, block);
        std::printf ("multi-out: layout %s, %d channels, kick out rms %.4f, hat out rms %.4f\n", ok ? "ok" : "REFUSED",
                     buf.getNumChannels(), buf.getRMSLevel (2, 0, buf.getNumSamples()), buf.getRMSLevel (12, 0, buf.getNumSamples()));
        if (! ok || buf.getNumChannels() != 18 || buf.getRMSLevel (2, 0, buf.getNumSamples()) < 0.001f) { ++failures; std::printf ("   ^ FAIL\n"); }
    }

    // GUI snapshot (while "playing" so read heads show)
    {
        proc.applyFactoryPreset (0);
        head.ppq = 3.3;
        juce::AudioBuffer<float> tmp (proc.getTotalNumOutputChannels(), block);
        juce::MidiBuffer midi;
        proc.processBlock (tmp, midi);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile ("gui.png");
        f.deleteFile();
        juce::PNGImageFormat png;
        if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
        std::printf ("gui snapshot %dx%d\n", img.getWidth(), img.getHeight());

        // a hand-painted Enso on ring 1 + random strokes elsewhere
        proc.randomiseAll();
        proc.editStroke (0, 0, [] (enso::Stroke& st)
        {
            st.clear();
            float a = 0.03f;
            for (int k = 0; k < 160; ++k)
            {
                const float t = (float) k / 160.0f;
                const float ink = 1.0f - 0.75f * t + 0.1f * std::sin (t * 40.0f);
                const float wob = 0.5f * std::sin (t * 9.0f) + 0.2f * std::sin (t * 53.0f);
                enso::paintArc (st, a, a + 0.0055f, ink, ink, wob, wob);
                a += 0.0055f;
            }
        });
        std::unique_ptr<juce::AudioProcessorEditor> ed2 (proc.createEditor());
        auto img2 = ed2->createComponentSnapshot (ed2->getLocalBounds(), true, 1.0f);
        auto f2 = outDir.getChildFile ("gui_random.png");
        f2.deleteFile();
        if (auto os = f2.createOutputStream()) png.writeImageToStream (img2, *os);
    }

    std::printf (failures == 0 ? "ALL OK\n" : "%d FAILURES\n", failures);
    return failures == 0 ? 0 : 1;
}
