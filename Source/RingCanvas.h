#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

/** The central drawing surface: eight Ensō rings painted with a brush. */
class RingCanvas : public juce::Component, private juce::Timer
{
public:
    enum class Tool { Brush, Eraser, Smooth };

    explicit RingCanvas (EnsoProcessor&);
    ~RingCanvas() override;

    std::function<void (int)> onRingSelected;

    void setTool (Tool t) { tool = t; }
    Tool getTool() const noexcept { return tool; }
    void setGridMode (bool g) { gridMode = g; repaint(); }
    bool getGridMode() const noexcept { return gridMode; }
    void setInkAmount (float a) { inkAmount = juce::jlimit (0.1f, 1.0f, a); }
    void setSelectedRing (int r);
    int  getSelectedRing() const noexcept { return selectedRing; }

    void undo();
    bool canUndo() const noexcept { return ! undoStack.empty(); }
    void pushUndo (int ring);
    void pushUndoAll();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void timerCallback() override { refresh(); }
    void refresh();
    void renderBackground();
    void renderRing (int ring);

    float ringRadius (int ring) const noexcept { return rOut - (float) ring * spacing; }
    juce::Point<float> polar (float turn, float radius) const noexcept;
    float turnAt (juce::Point<float> p) const noexcept;
    int   ringAt (float dist) const noexcept;
    float strokeTurnFromDisplay (int ring, float displayTurn) const;
    float rotTurn (int ring) const;

    EnsoProcessor& proc;
    Tool  tool = Tool::Brush;
    bool  gridMode = false;
    float inkAmount = 0.85f;
    int   selectedRing = 0, hoverRing = -1;

    // geometry
    juce::Point<float> centre;
    float radius = 100, rOut = 90, rIn = 30, spacing = 8, maxWidth = 6;

    // caches
    juce::Image background, vortex;
    std::array<juce::Image, enso::kNumRings> ringImg;
    std::array<bool, enso::kNumRings> ringDirty {};
    std::array<enso::Stroke, enso::kNumRings> strokes;
    std::array<uint32_t, enso::kNumRings> seenVersion {};
    std::array<int, enso::kNumRings> seenSteps {}, seenRot {};
    std::array<std::array<enso::StepHit, enso::kMaxSteps>, enso::kNumRings> hits;
    float seenHand = -1.0f;
    int   seenSlot = -1;
    std::array<uint32_t, enso::kNumRings> seenHits {};
    std::array<float, enso::kNumRings> flash {};

    // drawing state
    int   activeRing = -1;
    bool  erasingDrag = false;
    float lastTurn = 0, lastInk = 0, lastWob = 0;
    double lastTime = 0;

    struct UndoItem { int slot, ring; enso::Stroke stroke; };
    std::vector<UndoItem> undoStack;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RingCanvas)
};
