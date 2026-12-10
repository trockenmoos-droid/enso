#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "RingCanvas.h"
#include "InkLook.h"

/** A rotary knob with its name above and value below. */
struct InkKnob
{
    juce::Slider slider;
    juce::Label  label;
    void init (juce::Component& parent, const juce::String& name, const juce::String& tip = {});
    void setBounds (juce::Rectangle<int> r);
};

/** Click: save the pattern as .mid – drag: drop it straight into the DAW. */
class MidiDragButton : public juce::TextButton
{
public:
    std::function<juce::File()> makeFile;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    bool didDrag = false;
};

/** Pattern slot button: right click opens copy / paste / clear. */
class SlotButton : public juce::TextButton
{
public:
    std::function<void()> onRightClick;
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { if (onRightClick) onRightClick(); return; }
        juce::TextButton::mouseDown (e);
    }
};

class EnsoEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit EnsoEditor (EnsoProcessor&);
    ~EnsoEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

    static constexpr int baseW = 1080, baseH = 760;

private:
    struct Content : juce::Component
    {
        std::function<void (juce::Graphics&)> onPaint;
        void paint (juce::Graphics& g) override { if (onPaint) onPaint (g); }
    };

    void paintContent (juce::Graphics&);
    void layout();
    void selectRing (int r);
    void timerCallback() override;
    void showSlotMenu (int slot);
    void savePreset();
    void loadPreset();
    juce::File exportMidiTemp();
    void exportMidiDialog();
    void sectionTitle (juce::Graphics&, juce::Rectangle<int>, const juce::String&);

    EnsoProcessor& proc;
    enso::InkLook look;
    Content content;
    juce::Image paperBg, spiral, drybrush;
    juce::TooltipWindow tooltips { this, 600 };

    RingCanvas canvas;

    juce::ComboBox presetBox;
    juce::TextButton prevPreset { "<" }, nextPreset { ">" }, savePresetBtn, loadPresetBtn;

    juce::TextButton toolBrush, toolEraser, toolSmooth, gridBtn, undoBtn;
    SlotButton slotBtn[enso::kNumSlots];
    juce::TextButton randomAllBtn, randomRingBtn, clearRingBtn;
    MidiDragButton midiBtn;

    InkKnob hand, inkAmt;
    juce::TextButton ringTab[enso::kNumRings];
    InkKnob steps, rot;
    juce::ComboBox rateBox, dirBox;
    juce::TextButton muteBtn, auditionBtn;
    InkKnob pitch, decay, color, level, pan;
    InkKnob sat, comp, room, out;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SA> handA, satA, compA, roomA, outA;
    std::unique_ptr<SA> stepsA, rotA, pitchA, decayA, colorA, levelA, panA;
    std::unique_ptr<CA> rateA, dirA;
    std::unique_ptr<BA> muteA;

    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<enso::Pattern> clipboard;
    int selectedRing = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EnsoEditor)
};
