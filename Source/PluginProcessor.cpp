#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

using namespace enso;

juce::AudioProcessor::BusesProperties EnsoProcessor::makeBuses()
{
    auto b = juce::AudioProcessor::BusesProperties()
                 .withOutput ("Summe", juce::AudioChannelSet::stereo(), true);
    for (int r = 0; r < kNumRings; ++r)
        b = b.withOutput (voiceNames()[r], juce::AudioChannelSet::stereo(), false);
    return b;
}

EnsoProcessor::EnsoProcessor()
    : juce::AudioProcessor (makeBuses()),
      apvts (*this, nullptr, "ENSO", createLayout())
{
    for (int r = 0; r < kNumRings; ++r)
    {
        headTurn[r].store (-1.0f);
        hitCount[r].store (0);
        lastHitVel[r].store (0.0f);
        pSteps[r] = apvts.getRawParameterValue (ID::ring (r, "steps"));
        pRate[r]  = apvts.getRawParameterValue (ID::ring (r, "rate"));
        pRot[r]   = apvts.getRawParameterValue (ID::ring (r, "rot"));
        pDir[r]   = apvts.getRawParameterValue (ID::ring (r, "dir"));
        pMute[r]  = apvts.getRawParameterValue (ID::ring (r, "mute"));
        pPitch[r] = apvts.getRawParameterValue (ID::voice (r, "pitch"));
        pDecay[r] = apvts.getRawParameterValue (ID::voice (r, "decay"));
        pColor[r] = apvts.getRawParameterValue (ID::voice (r, "color"));
        pLevel[r] = apvts.getRawParameterValue (ID::voice (r, "level"));
        pPan[r]   = apvts.getRawParameterValue (ID::voice (r, "pan"));
    }
    pHand = apvts.getRawParameterValue (ID::handwriting);
    pSat  = apvts.getRawParameterValue (ID::sat);
    pComp = apvts.getRawParameterValue (ID::comp);
    pRoom = apvts.getRawParameterValue (ID::room);
    pOut  = apvts.getRawParameterValue (ID::out);

    for (auto& s : versions)
        for (auto& v : s) v.store (1);

    applyFactoryPreset (0);
}

juce::AudioProcessorValueTreeState::ParameterLayout EnsoProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto pct  = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })
                                               .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue() / 100.0f; });
    auto db   = AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return v <= -47.9f ? String ("-inf dB") : String (v, 1) + " dB"; });
    auto semi = AudioParameterFloatAttributes().withLabel ("st").withStringFromValueFunction ([] (float v, int) { return (v > 0.0f ? "+" : "") + String (v, 1) + " st"; });
    auto panA = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                {
                    const int p = roundToInt (v * 100.0f);
                    return p == 0 ? String ("Mitte") : (p < 0 ? "L " + String (-p) : "R " + String (p));
                });

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ID::handwriting, 1 }, "Handschrift",
                    NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)); })));

    for (int r = 0; r < kNumRings; ++r)
    {
        const auto vn = voiceNames()[r];
        const auto rn = "Ring " + String (r + 1) + " ";
        layout.add (std::make_unique<AudioParameterInt> (ParameterID { ID::ring (r, "steps"), 1 }, rn + "Schritte", 1, kMaxSteps, 16));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ID::ring (r, "rate"), 1 }, rn + "Teiler", rateNames(), 2));
        layout.add (std::make_unique<AudioParameterInt> (ParameterID { ID::ring (r, "rot"), 1 }, rn + "Drehen", 0, kMaxSteps - 1, 0));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ID::ring (r, "dir"), 1 }, rn + "Richtung", directionNames(), 0));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { ID::ring (r, "mute"), 1 }, rn + "Stumm", false));

        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ID::voice (r, "pitch"), 1 }, vn + " Tonhoehe",
                        NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, semi));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ID::voice (r, "decay"), 1 }, vn + " Abklingen",
                        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f, pct));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ID::voice (r, "color"), 1 }, vn + " Material",
                        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f, pct));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ID::voice (r, "level"), 1 }, vn + " Lautstaerke",
                        NormalisableRange<float> (-48.0f, 6.0f, 0.1f, 2.0f), 0.0f, db));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ID::voice (r, "pan"), 1 }, vn + " Panorama",
                        NormalisableRange<float> (-1.0f, 1.0f, 0.001f), 0.0f, panA));
    }

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ID::sat, 1 },  "Saettigung", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.15f, pct));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ID::comp, 1 }, "Kompressor", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.2f, pct));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ID::room, 1 }, "Raum",       NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.15f, pct));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ID::out, 1 },  "Ausgang",
                    NormalisableRange<float> (-24.0f, 6.0f, 0.1f), 0.0f, db));
    return layout;
}

bool EnsoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.inputBuses.size() > 0)
        for (auto& in : layouts.inputBuses)
            if (! in.isDisabled()) return false;

    if (layouts.outputBuses.isEmpty() || layouts.outputBuses[0] != juce::AudioChannelSet::stereo())
        return false;

    for (int i = 1; i < layouts.outputBuses.size(); ++i)
    {
        const auto& set = layouts.outputBuses[i];
        if (! set.isDisabled() && set != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void EnsoProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    for (auto& v : voices) v.prepare (sampleRate);
    for (int r = 0; r < kNumRings; ++r)
    {
        gainL[(size_t) r].reset (sampleRate, 0.02);
        gainR[(size_t) r].reset (sampleRate, 0.02);
    }
    outGain.reset (sampleRate, 0.03);
    satAmt.reset (sampleRate, 0.03);
    roomAmt.reset (sampleRate, 0.05);
    voiceBuffer.setSize (kNumRings, juce::jmax (1, samplesPerBlock));

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) juce::jmax (1, samplesPerBlock), 2 };
    compressor.prepare (spec);
    compressor.setAttack (5.0f);
    compressor.setRelease (120.0f);
    reverb.setSampleRate (sampleRate);
    reverb.reset();
    lastPpqEnd = -1.0e9;
    dirtyMask.store (0xffu);
}

// ---------------------------------------------------------------------------
Stroke EnsoProcessor::getStroke (int slot, int ring) const
{
    const juce::SpinLock::ScopedLockType sl (patternLock);
    return slots[(size_t) slot].rings[(size_t) ring];
}

Pattern EnsoProcessor::getPattern (int slot) const
{
    const juce::SpinLock::ScopedLockType sl (patternLock);
    return slots[(size_t) slot];
}

void EnsoProcessor::editStroke (int slot, int ring, const std::function<void (Stroke&)>& fn)
{
    {
        const juce::SpinLock::ScopedLockType sl (patternLock);
        fn (slots[(size_t) slot].rings[(size_t) ring]);
    }
    versions[(size_t) slot][(size_t) ring].fetch_add (1);
    dirtyMask.fetch_or (1u << slot);
}

void EnsoProcessor::setPattern (int slot, const Pattern& p)
{
    {
        const juce::SpinLock::ScopedLockType sl (patternLock);
        slots[(size_t) slot] = p;
    }
    for (auto& v : versions[(size_t) slot]) v.fetch_add (1);
    dirtyMask.fetch_or (1u << slot);
}

void EnsoProcessor::selectSlot (int slot)
{
    currentSlot.store (juce::jlimit (0, kNumSlots - 1, slot));
}

int EnsoProcessor::getRingInt (int ring, const char* what) const
{
    return (int) std::lround (apvts.getRawParameterValue (ID::ring (ring, what))->load());
}

void EnsoProcessor::randomiseRing (int ring, int slot)
{
    if (slot < 0) slot = currentSlot.load();
    juce::Random rnd;
    const int steps = getRingInt (ring, "steps");
    editStroke (slot, ring, [&] (Stroke& s) { randomEnso (s, steps, ring, rnd); });
}

void EnsoProcessor::randomiseAll()
{
    for (int r = 0; r < kNumRings; ++r)
        randomiseRing (r);
}

void EnsoProcessor::pullPatternsIfDirty()
{
    if (dirtyMask.load() == 0)
        return;
    const juce::SpinLock::ScopedTryLockType tl (patternLock);
    if (! tl.isLocked())
        return;
    const auto mask = dirtyMask.exchange (0);
    for (int s = 0; s < kNumSlots; ++s)
        if (mask & (1u << s))
        {
            audioSlots[(size_t) s] = slots[(size_t) s];
            for (int r = 0; r < kNumRings; ++r)
                audioVer[(size_t) s][(size_t) r] = versions[(size_t) s][(size_t) r].load();
        }
}

void EnsoProcessor::triggerVoice (int ring, float vel) noexcept
{
    VoiceParams vp;
    vp.pitch = pPitch[ring]->load();
    vp.decay = pDecay[ring]->load();
    vp.color = pColor[ring]->load();
    voices[(size_t) ring].trigger (ring, vel, vp);
    hitCount[ring].fetch_add (1);
    lastHitVel[ring].store (vel);
}

// ---------------------------------------------------------------------------
void EnsoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    pullPatternsIfDirty();

    const int n = buffer.getNumSamples();
    buffer.clear();
    if (n == 0) return;
    if (voiceBuffer.getNumSamples() < n)
        voiceBuffer.setSize (kNumRings, n, false, false, true);

    // ---- host time ------------------------------------------------------
    bool playing = false;
    double ppq = 0.0, bpm = 120.0;
    int num = 4, den = 4;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            playing = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) ppq = *p; else playing = false;
            if (auto b = pos->getBpm()) bpm = juce::jmax (1.0, *b);
            if (auto ts = pos->getTimeSignature()) { num = juce::jmax (1, ts->numerator); den = juce::jmax (1, ts->denominator); }
        }
    const double barPpq = (double) num * 4.0 / (double) den;
    lastBarPpq.store (barPpq);
    hostPlaying.store (playing);
    const double spp = sr * 60.0 / bpm;   // samples per quarter note

    struct Ev { int offset; int ring; float vel; };
    Ev events[256];
    int numEv = 0;
    auto addEvent = [&] (int off, int ring, float vel)
    {
        if (numEv < 256) events[numEv++] = { juce::jlimit (0, n - 1, off), ring, vel };
    };

    // ---- MIDI in --------------------------------------------------------
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (msg.isNoteOn())
        {
            const int note = msg.getNoteNumber();
            if (note >= kVoiceNoteBase && note < kVoiceNoteBase + kNumRings)
                addEvent (meta.samplePosition, note - kVoiceNoteBase, msg.getFloatVelocity());
            else if (note >= kPatternNoteBase && note < kPatternNoteBase + kNumSlots)
                queuedSlot = note - kPatternNoteBase;
        }
        else if (msg.isProgramChange() && msg.getProgramChangeNumber() < kNumSlots)
        {
            queuedSlot = msg.getProgramChangeNumber();
        }
    }

    if (const auto aud = auditionMask.exchange (0))
        for (int r = 0; r < kNumRings; ++r)
            if (aud & (1u << r)) addEvent (0, r, 0.85f);

    // ---- sequencer ------------------------------------------------------
    if (playing)
    {
        double start = ppq;
        if (std::abs (start - lastPpqEnd) < 1.0e-6) start = lastPpqEnd;
        const double end = start + (double) n / spp;
        lastPpqEnd = end;

        if (queuedSlot >= 0)
        {
            const bool crossesBar = std::floor (start / barPpq) != std::floor (end / barPpq)
                                    || std::abs (start / barPpq - std::round (start / barPpq)) < 1.0e-9;
            if (crossesBar) { currentSlot.store (queuedSlot); queuedSlot = -1; }
        }

        const int slot  = currentSlot.load();
        const float hand = pHand->load() / 100.0f;

        for (int r = 0; r < kNumRings; ++r)
        {
            const int steps = juce::jlimit (1, kMaxSteps, (int) std::lround (pSteps[r]->load()));
            const int rate  = (int) std::lround (pRate[r]->load());
            const int rot   = (int) std::lround (pRot[r]->load());
            const int dir   = (int) std::lround (pDir[r]->load());
            const double len = stepLengthPpq (rate, steps, barPpq);

            auto& cache = ringCache[(size_t) r];
            const uint32_t ver = audioVer[(size_t) slot][(size_t) r];
            if (cache.slot != slot || cache.version != ver || cache.steps != steps || std::abs (cache.hand - hand) > 1.0e-4f)
            {
                computeSteps (audioSlots[(size_t) slot].rings[(size_t) r], steps, hand, cache.hits);
                cache.slot = slot; cache.version = ver; cache.steps = steps; cache.hand = hand;
            }

            // read head for the GUI
            {
                const double kNow = start / len;
                const auto kFloor = (long long) std::floor (kNow);
                const int head = headIndex (kFloor, steps, dir);
                float sign = 1.0f;
                if (dir == 1) sign = -1.0f;
                else if (dir == 2 && steps > 1) sign = posMod (kFloor, 2 * steps - 2) < steps - 1 ? 1.0f : -1.0f;
                const float turn = ((float) head + sign * (float) (kNow - (double) kFloor)) / (float) steps;
                headTurn[r].store (wrapTurn (turn));
            }

            if (pMute[r]->load() > 0.5f)
                continue;

            const auto k0 = (long long) std::floor (start / len - 0.5);
            const auto k1 = std::min (k0 + 512, (long long) std::floor (end / len + 0.5));
            for (auto k = k0; k <= k1; ++k)
            {
                const int head = headIndex (k, steps, dir);
                const auto& hit = cache.hits[strokeStep (head, steps, rot)];
                if (! hit.on) continue;
                const double tt = ((double) k + hit.shift) * len;
                if (tt >= start && tt < end)
                    addEvent ((int) ((tt - start) * spp), r, hit.vel);
            }
        }
    }
    else
    {
        lastPpqEnd = -1.0e9;
        if (queuedSlot >= 0) { currentSlot.store (queuedSlot); queuedSlot = -1; }
    }

    // sort events by time (small n, insertion sort)
    for (int i = 1; i < numEv; ++i)
    {
        auto e = events[i];
        int j = i - 1;
        while (j >= 0 && events[j].offset > e.offset) { events[j + 1] = events[j]; --j; }
        events[j + 1] = e;
    }

    // ---- voices ---------------------------------------------------------
    int ei = 0;
    for (int s = 0; s < n; ++s)
    {
        while (ei < numEv && events[ei].offset == s)
        {
            triggerVoice (events[ei].ring, events[ei].vel);
            ++ei;
        }
        for (int r = 0; r < kNumRings; ++r)
            voiceBuffer.setSample (r, s, voices[(size_t) r].process());
    }

    // ---- mix: stereo sum + dry individual outs ----------------------------
    auto mainBus = getBusBuffer (buffer, false, 0);
    float* L = mainBus.getWritePointer (0);
    float* R = mainBus.getNumChannels() > 1 ? mainBus.getWritePointer (1) : nullptr;

    for (int r = 0; r < kNumRings; ++r)
    {
        const float lvl = 0.78f * juce::Decibels::decibelsToGain (pLevel[r]->load(), -47.9f);   // headroom
        const float pan = juce::jlimit (-1.0f, 1.0f, pPan[r]->load());
        const float ang = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        gainL[(size_t) r].setTargetValue (lvl * std::cos (ang) * 1.41421356f);
        gainR[(size_t) r].setTargetValue (lvl * std::sin (ang) * 1.41421356f);

        float* auxL = nullptr; float* auxR = nullptr;
        if (r + 1 < getBusCount (false))
            if (auto* bus = getBus (false, r + 1); bus != nullptr && bus->isEnabled())
            {
                auto aux = getBusBuffer (buffer, false, r + 1);
                if (aux.getNumChannels() > 0) auxL = aux.getWritePointer (0);
                if (aux.getNumChannels() > 1) auxR = aux.getWritePointer (1);
            }

        const float* v = voiceBuffer.getReadPointer (r);
        for (int s = 0; s < n; ++s)
        {
            const float gl = gainL[(size_t) r].getNextValue();
            const float gr = gainR[(size_t) r].getNextValue();
            const float l = v[s] * gl, rr = v[s] * gr;
            L[s] += l;
            if (R) R[s] += rr;
            if (auxL) auxL[s] = l;
            if (auxR) auxR[s] = rr;
        }
    }

    // ---- bus: saturation → compressor → room → output -----------------------
    satAmt.setTargetValue (pSat->load());
    for (int s = 0; s < n; ++s)
    {
        const float a = satAmt.getNextValue();
        if (a <= 0.0001f) continue;
        const float drive = 1.0f + 9.0f * a;
        const float norm  = 1.0f / std::sqrt (drive);
        L[s] = L[s] + a * (std::tanh (L[s] * drive) * norm * 1.2f - L[s]);
        if (R) R[s] = R[s] + a * (std::tanh (R[s] * drive) * norm * 1.2f - R[s]);
    }

    const float comp = pComp->load();
    if (comp > 0.001f && R != nullptr)
    {
        compressor.setThreshold (-comp * 30.0f);
        compressor.setRatio (1.0f + comp * 7.0f);
        juce::dsp::AudioBlock<float> block (mainBus);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        compressor.process (ctx);
        mainBus.applyGain (juce::Decibels::decibelsToGain (comp * 6.0f));
    }

    const float roomV = pRoom->load();
    if (roomV > 0.001f && R != nullptr)
    {
        juce::Reverb::Parameters rp;
        rp.roomSize = 0.32f + 0.25f * roomV;
        rp.damping  = 0.62f;
        rp.width    = 0.9f;
        rp.wetLevel = 0.3f * roomV;
        rp.dryLevel = 0.5f;   // juce::Reverb scales dry by 2
        reverb.setParameters (rp);
        reverb.processStereo (L, R, n);
    }

    outGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    for (int s = 0; s < n; ++s)
    {
        const float g = outGain.getNextValue();
        L[s] *= g;
        if (R) R[s] *= g;
    }

    midi.clear();
}

// ---------------------------------------------------------------------------
juce::AudioProcessorEditor* EnsoProcessor::createEditor() { return new EnsoEditor (*this); }

int EnsoProcessor::getNumPrograms() { return numFactoryPresets(); }

void EnsoProcessor::setCurrentProgram (int index)
{
    if (index >= 0 && index < numFactoryPresets())
        applyFactoryPreset (index);
}

const juce::String EnsoProcessor::getProgramName (int index) { return factoryPresetName (index); }

void EnsoProcessor::applyFactoryPreset (int index)
{
    currentProgram = juce::jlimit (0, numFactoryPresets() - 1, index);
    buildFactoryPreset (currentProgram, *this);
}

// ---------------------------------------------------------------------------
void EnsoProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    if (xml == nullptr) return;

    auto* pats = xml->createNewChildElement ("ENSO_PATTERNS");
    pats->setAttribute ("current", currentSlot.load());
    pats->setAttribute ("program", currentProgram);
    pats->setAttribute ("version", ENSO_VERSION_STRING);
    for (int s = 0; s < kNumSlots; ++s)
    {
        const auto p = getPattern (s);
        for (int r = 0; r < kNumRings; ++r)
        {
            if (p.rings[(size_t) r].isEmpty()) continue;
            auto* e = pats->createNewChildElement ("STROKE");
            e->setAttribute ("slot", s);
            e->setAttribute ("ring", r);
            e->setAttribute ("data", strokeToString (p.rings[(size_t) r]));
        }
    }
    copyXmlToBinary (*xml, destData);
}

void EnsoProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    if (auto* pats = xml->getChildByName ("ENSO_PATTERNS"))
    {
        std::array<Pattern, kNumSlots> loaded {};
        for (auto* e : pats->getChildWithTagNameIterator ("STROKE"))
        {
            const int s = e->getIntAttribute ("slot", -1), r = e->getIntAttribute ("ring", -1);
            if (juce::isPositiveAndBelow (s, kNumSlots) && juce::isPositiveAndBelow (r, kNumRings))
                strokeFromString (loaded[(size_t) s].rings[(size_t) r], e->getStringAttribute ("data"));
        }
        for (int s = 0; s < kNumSlots; ++s)
            setPattern (s, loaded[(size_t) s]);
        selectSlot (pats->getIntAttribute ("current", 0));
        currentProgram = pats->getIntAttribute ("program", 0);
        xml->removeChildElement (pats, true);
    }
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

bool EnsoProcessor::saveUserPreset (const juce::File& f)
{
    juce::MemoryBlock mb;
    getStateInformation (mb);
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (mb.getData(), (int) mb.getSize()));
    return xml != nullptr && xml->writeTo (f);
}

bool EnsoProcessor::loadUserPreset (const juce::File& f)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr) return false;
    juce::MemoryBlock mb;
    copyXmlToBinary (*xml, mb);
    setStateInformation (mb.getData(), (int) mb.getSize());
    return true;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EnsoProcessor(); }
