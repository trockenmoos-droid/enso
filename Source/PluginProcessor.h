#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Stroke.h"
#include "Voices.h"
#include "Timing.h"

namespace enso
{
namespace ID
{
    inline juce::String ring (int r, const char* what)  { return "r" + juce::String (r + 1) + "_" + what; }
    inline juce::String voice (int r, const char* what) { return "v" + juce::String (r + 1) + "_" + what; }
    static constexpr const char* handwriting = "handwriting";
    static constexpr const char* sat   = "bus_sat";
    static constexpr const char* comp  = "bus_comp";
    static constexpr const char* room  = "bus_room";
    static constexpr const char* out   = "bus_out";
}

constexpr int kVoiceNoteBase   = 36;  // C1 … G1 trigger the eight voices
constexpr int kPatternNoteBase = 24;  // C0 … G0 select pattern slots 1–8
}

class EnsoProcessor : public juce::AudioProcessor
{
public:
    EnsoProcessor();
    ~EnsoProcessor() override = default;

    // ---- AudioProcessor ---------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ENSO"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- ENSŌ API (message thread) ---------------------------------------
    juce::AudioProcessorValueTreeState apvts;

    /** Thread-safe read of a ring's stroke. */
    enso::Stroke getStroke (int slot, int ring) const;
    /** Edit a ring's stroke; the change reaches the audio thread on the next block. */
    void editStroke (int slot, int ring, const std::function<void (enso::Stroke&)>& fn);
    void setStroke (int slot, int ring, const enso::Stroke& s) { editStroke (slot, ring, [&] (enso::Stroke& d) { d = s; }); }
    enso::Pattern getPattern (int slot) const;
    void setPattern (int slot, const enso::Pattern& p);
    /** Bumped on every edit – the GUI uses it to know when to repaint a ring. */
    uint32_t getStrokeVersion (int slot, int ring) const noexcept { return versions[(size_t) slot][(size_t) ring].load(); }

    int  getCurrentSlot() const noexcept { return currentSlot.load(); }
    void selectSlot (int slot);   // immediate (GUI)

    void randomiseRing (int ring, int slot = -1);
    void randomiseAll();

    void audition (int ring) noexcept { auditionMask.fetch_or (1u << ring); }

    int  getRingInt (int ring, const char* what) const;
    float getHandwriting() const { return apvts.getRawParameterValue (enso::ID::handwriting)->load() / 100.0f; }
    double getBarPpq() const noexcept { return lastBarPpq.load(); }

    // playhead feedback for the GUI
    std::atomic<float>    headTurn[enso::kNumRings];   // bar-aligned angle of the read head (turns), -1 = idle
    std::atomic<uint32_t> hitCount[enso::kNumRings];
    std::atomic<float>    lastHitVel[enso::kNumRings];
    std::atomic<bool>     hostPlaying { false };

    // presets
    void applyFactoryPreset (int index);
    bool saveUserPreset (const juce::File&);
    bool loadUserPreset (const juce::File&);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static BusesProperties makeBuses();
    void pullPatternsIfDirty();
    void triggerVoice (int ring, float vel) noexcept;

    // master copy (message thread, guarded)
    mutable juce::SpinLock patternLock;
    std::array<enso::Pattern, enso::kNumSlots> slots;
    std::atomic<uint32_t> dirtyMask { 0xffu };
    std::array<std::array<std::atomic<uint32_t>, enso::kNumRings>, enso::kNumSlots> versions;

    // audio-thread copy
    std::array<enso::Pattern, enso::kNumSlots> audioSlots;
    struct RingCache { uint32_t version = 0xffffffffu; int steps = -1; float hand = -1.0f; int slot = -1;
                       enso::StepHit hits[enso::kMaxSteps]; };
    std::array<RingCache, enso::kNumRings> ringCache;
    std::array<std::array<uint32_t, enso::kNumRings>, enso::kNumSlots> audioVer {};

    std::atomic<int> currentSlot { 0 };
    int queuedSlot = -1;
    std::atomic<uint32_t> auditionMask { 0 };

    std::array<enso::VoiceSlot, enso::kNumRings> voices;
    std::array<juce::LinearSmoothedValue<float>, enso::kNumRings> gainL, gainR;
    juce::AudioBuffer<float> voiceBuffer;

    // bus
    juce::dsp::Compressor<float> compressor;
    juce::Reverb reverb;
    juce::LinearSmoothedValue<float> outGain, satAmt, roomAmt;

    double sr = 44100.0;
    double lastPpqEnd = -1.0e9;
    std::atomic<double> lastBarPpq { 4.0 };
    int currentProgram = 0;

    // raw parameter pointers
    std::atomic<float>* pSteps[enso::kNumRings] {};
    std::atomic<float>* pRate[enso::kNumRings] {};
    std::atomic<float>* pRot[enso::kNumRings] {};
    std::atomic<float>* pDir[enso::kNumRings] {};
    std::atomic<float>* pMute[enso::kNumRings] {};
    std::atomic<float>* pPitch[enso::kNumRings] {};
    std::atomic<float>* pDecay[enso::kNumRings] {};
    std::atomic<float>* pColor[enso::kNumRings] {};
    std::atomic<float>* pLevel[enso::kNumRings] {};
    std::atomic<float>* pPan[enso::kNumRings] {};
    std::atomic<float>* pHand = nullptr, *pSat = nullptr, *pComp = nullptr, *pRoom = nullptr, *pOut = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EnsoProcessor)
};
