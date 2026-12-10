#include "PluginEditor.h"
#include "MidiExport.h"
#include "Presets.h"
#include "BinaryData.h"

using namespace enso;

static juce::String u8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }

// ---------------------------------------------------------------------------
void InkKnob::init (juce::Component& parent, const juce::String& name, const juce::String& tip)
{
    slider.setName (name);
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 16);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    slider.setTooltip (tip);
    label.setText (name, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (InkLook::uiFont (12.5f, true));
    label.setColour (juce::Label::textColourId, Ink::moss);
    label.setInterceptsMouseClicks (false, false);
    parent.addAndMakeVisible (slider);
    parent.addAndMakeVisible (label);
}

void InkKnob::setBounds (juce::Rectangle<int> r)
{
    label.setBounds (r.removeFromTop (15));
    slider.setBounds (r);
}

// ---------------------------------------------------------------------------
void MidiDragButton::mouseDown (const juce::MouseEvent& e)
{
    didDrag = false;
    juce::TextButton::mouseDown (e);
}

void MidiDragButton::mouseDrag (const juce::MouseEvent& e)
{
    if (didDrag || e.getDistanceFromDragStart() < 6 || ! makeFile) return;
    didDrag = true;
    const auto f = makeFile();
    if (f.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

void MidiDragButton::mouseUp (const juce::MouseEvent& e)
{
    if (didDrag)
    {
        didDrag = false;
        setState (juce::Button::buttonNormal);
        return;
    }
    juce::TextButton::mouseUp (e);
}

// ---------------------------------------------------------------------------
EnsoEditor::EnsoEditor (EnsoProcessor& p)
    : juce::AudioProcessorEditor (p), proc (p), canvas (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (content);
    content.setBounds (0, 0, baseW, baseH);
    content.onPaint = [this] (juce::Graphics& g) { paintContent (g); };

    paperBg  = makePaperImage (baseW, baseH, 0xa11e7u, Ink::paper);
    spiral   = juce::ImageCache::getFromMemory (BinaryData::spiral_png, BinaryData::spiral_pngSize);
    drybrush = juce::ImageCache::getFromMemory (BinaryData::drybrush_png, BinaryData::drybrush_pngSize);

    content.addAndMakeVisible (canvas);
    canvas.onRingSelected = [this] (int r) { selectRing (r); };

    // ---- presets ----------------------------------------------------------
    for (int i = 0; i < numFactoryPresets(); ++i)
        presetBox.addItem (factoryPresetName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.setTooltip ("Presets by trockenmoos - jeweils 8 Muster (1 = Original, 2-8 = Variationen)");
    presetBox.onChange = [this]
    {
        if (presetBox.getSelectedId() > 0)
            proc.applyFactoryPreset (presetBox.getSelectedId() - 1);
    };
    prevPreset.onClick = [this] { presetBox.setSelectedId (juce::jmax (1, presetBox.getSelectedId() - 1)); };
    nextPreset.onClick = [this] { presetBox.setSelectedId (juce::jmin (presetBox.getNumItems(), presetBox.getSelectedId() + 1)); };
    savePresetBtn.setButtonText ("Sichern");
    loadPresetBtn.setButtonText ("Laden");
    savePresetBtn.setTooltip ("Eigenes Preset (alle Muster + Klang) als .enso-Datei sichern");
    loadPresetBtn.setTooltip (u8 ("Eigenes .enso-Preset laden"));
    savePresetBtn.onClick = [this] { savePreset(); };
    loadPresetBtn.onClick = [this] { loadPreset(); };
    for (auto* c : { (juce::Component*) &presetBox, (juce::Component*) &prevPreset, (juce::Component*) &nextPreset,
                     (juce::Component*) &savePresetBtn, (juce::Component*) &loadPresetBtn })
        content.addAndMakeVisible (c);

    // ---- tools --------------------------------------------------------------
    toolBrush.setButtonText ("Pinsel");
    toolEraser.setButtonText ("Radierer");
    toolSmooth.setButtonText (u8 ("Gl\xc3\xa4tten"));
    gridBtn.setButtonText ("Raster");
    undoBtn.setButtonText (u8 ("Zur\xc3\xbc" "ck"));
    toolBrush.setTooltip (u8 ("Ring mit der Maus nachziehen: langsam = kr\xc3\xa4" "ftiger Strich (laut), schnell = d\xc3\xbc" "nn (leise). Shift = zarter Strich, Rechtsklick = radieren."));
    toolEraser.setTooltip (u8 ("Strich wegnehmen \xe2\x80\x93 L\xc3\xbc" "cken sind Pausen."));
    toolSmooth.setTooltip (u8 ("Strich gl\xc3\xa4tten: gleichm\xc3\xa4\xc3\x9figere St\xc3\xa4rke, weniger Zittern (= exakteres Timing)."));
    gridBtn.setTooltip (u8 ("Schrittraster: Klick auf einen Schritt setzt/l\xc3\xb6scht einen sauberen Tupfer. Mausrad = Anschlag."));
    undoBtn.setTooltip (u8 ("Letzten Strich r\xc3\xbc" "ckg\xc3\xa4ngig machen"));
    for (auto* b : { &toolBrush, &toolEraser, &toolSmooth })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (101);
        content.addAndMakeVisible (b);
    }
    toolBrush.setToggleState (true, juce::dontSendNotification);
    toolBrush.onClick  = [this] { canvas.setTool (RingCanvas::Tool::Brush); };
    toolEraser.onClick = [this] { canvas.setTool (RingCanvas::Tool::Eraser); };
    toolSmooth.onClick = [this] { canvas.setTool (RingCanvas::Tool::Smooth); };
    gridBtn.setClickingTogglesState (true);
    gridBtn.getProperties().set ("accent", true);
    gridBtn.onClick = [this] { canvas.setGridMode (gridBtn.getToggleState()); };
    undoBtn.onClick = [this] { canvas.undo(); };
    content.addAndMakeVisible (gridBtn);
    content.addAndMakeVisible (undoBtn);

    // ---- pattern slots --------------------------------------------------------
    for (int i = 0; i < kNumSlots; ++i)
    {
        auto& b = slotBtn[i];
        b.setButtonText (juce::String (i + 1));
        b.setClickingTogglesState (false);
        b.getProperties().set ("accent", true);
        b.setTooltip (u8 ("Musterplatz ") + juce::String (i + 1) + u8 (" \xe2\x80\x93 Rechtsklick: Kopieren / Einf\xc3\xbcgen / Leeren. Per MIDI: Note ")
                      + juce::MidiMessage::getMidiNoteName (kPatternNoteBase + i, true, true, 3) + " oder Program Change " + juce::String (i));
        b.onClick = [this, i] { proc.selectSlot (i); };
        b.onRightClick = [this, i] { showSlotMenu (i); };
        content.addAndMakeVisible (b);
    }
    randomAllBtn.setButtonText (u8 ("Zufalls-Ens\xc5\x8d"));
    randomAllBtn.setTooltip (u8 ("Malt f\xc3\xbcr jeden Ring einen neuen Strich (dieses Muster)"));
    randomAllBtn.onClick = [this] { canvas.pushUndoAll(); proc.randomiseAll(); };
    randomRingBtn.setButtonText ("Ring neu");
    randomRingBtn.setTooltip (u8 ("Neuer Zufallsstrich nur f\xc3\xbcr den gew\xc3\xa4hlten Ring"));
    randomRingBtn.onClick = [this] { canvas.pushUndo (selectedRing); proc.randomiseRing (selectedRing); };
    clearRingBtn.setButtonText ("Ring leeren");
    clearRingBtn.onClick = [this]
    {
        canvas.pushUndo (selectedRing);
        proc.editStroke (proc.getCurrentSlot(), selectedRing, [] (Stroke& s) { s.clear(); });
    };
    midiBtn.setButtonText (u8 ("MIDI \xe2\x87\xa3"));
    midiBtn.setTooltip (u8 ("Muster als MIDI (4 Takte, mit Handschrift): in die DAW ziehen \xe2\x80\x93 oder klicken zum Speichern"));
    midiBtn.makeFile = [this] { return exportMidiTemp(); };
    midiBtn.onClick = [this] { exportMidiDialog(); };
    for (auto* b : { &randomAllBtn, &randomRingBtn, &clearRingBtn })
        content.addAndMakeVisible (b);
    content.addAndMakeVisible (midiBtn);

    // ---- hand -----------------------------------------------------------------
    hand.init (content, "Handschrift", u8 ("Wie stark Zittern, Ausd\xc3\xbcnnen und Lage des Strichs Timing und Dynamik formen. 0 = exakt, 100 = sehr lebendig."));
    inkAmt.init (content, "Tusche", u8 ("Wie viel Tusche der Pinsel tr\xc3\xa4gt (maximale Strichst\xc3\xa4rke beim Malen)"));
    inkAmt.slider.setRange (0.1, 1.0, 0.01);
    inkAmt.slider.setValue (0.85, juce::dontSendNotification);
    inkAmt.slider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; };
    inkAmt.slider.updateText();
    inkAmt.slider.onValueChange = [this] { canvas.setInkAmount ((float) inkAmt.slider.getValue()); };
    handA = std::make_unique<SA> (proc.apvts, ID::handwriting, hand.slider);

    // ---- ring -----------------------------------------------------------------
    for (int r = 0; r < kNumRings; ++r)
    {
        auto& b = ringTab[r];
        b.setButtonText (voiceNames()[r]);
        b.setTooltip ("Ring " + juce::String (r + 1) + ": " + voiceNames()[r] + " (" + voiceRoles()[r] + ")" + u8 (" \xe2\x80\x93 MIDI-Note ")
                      + juce::MidiMessage::getMidiNoteName (kVoiceNoteBase + r, true, true, 3));
        b.setClickingTogglesState (true);
        b.setRadioGroupId (202);
        b.onClick = [this, r] { selectRing (r); };
        content.addAndMakeVisible (b);
    }
    steps.init (content, "Schritte", u8 ("Anzahl der Schritte im Ring \xe2\x80\x93 unterschiedliche Zahlen ergeben Polyrhythmen"));
    rot.init (content, "Drehen", u8 ("Ring drehen: verschiebt das Muster um Schritte"));
    rateBox.addItemList (rateNames(), 1);
    rateBox.setTooltip (u8 ("Geschwindigkeit: L\xc3\xa4nge eines Schritts \xe2\x80\x93 oder der ganze Kreis = 1 bzw. 2 Takte"));
    dirBox.addItemList (directionNames(), 1);
    dirBox.setTooltip ("Laufrichtung des Lesekopfs");
    muteBtn.setButtonText ("Stumm");
    muteBtn.setClickingTogglesState (true);
    auditionBtn.setButtonText (u8 ("H\xc3\xb6ren"));
    auditionBtn.setTooltip ("Stimme einmal anspielen");
    auditionBtn.onClick = [this] { proc.audition (selectedRing); };
    for (auto* c : { (juce::Component*) &rateBox, (juce::Component*) &dirBox, (juce::Component*) &muteBtn, (juce::Component*) &auditionBtn })
        content.addAndMakeVisible (c);

    // ---- sound ----------------------------------------------------------------
    pitch.init (content, u8 ("Tonh\xc3\xb6he"));
    decay.init (content, "Abklingen");
    color.init (content, "Material", u8 ("Klangfarbe des Materials (je Stimme anders: Holz, Papier, Topf, K\xc3\xb6rnung \xe2\x80\xa6)"));
    level.init (content, u8 ("Lautst\xc3\xa4rke"));
    pan.init (content, "Panorama");

    // ---- bus ------------------------------------------------------------------
    sat.init (content, u8 ("S\xc3\xa4ttigung"));
    comp.init (content, "Kompressor");
    room.init (content, "Raum", u8 ("Kleiner Atelierraum auf der Summe"));
    out.init (content, "Ausgang");
    satA  = std::make_unique<SA> (proc.apvts, ID::sat,  sat.slider);
    compA = std::make_unique<SA> (proc.apvts, ID::comp, comp.slider);
    roomA = std::make_unique<SA> (proc.apvts, ID::room, room.slider);
    outA  = std::make_unique<SA> (proc.apvts, ID::out,  out.slider);

    selectedRing = -1;
    selectRing (0);
    layout();

    setResizable (true, true);
    setResizeLimits (baseW * 6 / 10, baseH * 6 / 10, baseW * 2, baseH * 2);
    getConstrainer()->setFixedAspectRatio ((double) baseW / (double) baseH);
    setSize (baseW, baseH);
    startTimerHz (12);
}

EnsoEditor::~EnsoEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void EnsoEditor::resized()
{
    const float s = (float) getWidth() / (float) baseW;
    content.setTransform (juce::AffineTransform::scale (s));
}

void EnsoEditor::layout()
{
    canvas.setBounds (14, 72, 664, 664);

    presetBox.setBounds (612, 22, 266, 28);
    prevPreset.setBounds (882, 22, 28, 28);
    nextPreset.setBounds (912, 22, 28, 28);
    savePresetBtn.setBounds (946, 22, 58, 28);
    loadPresetBtn.setBounds (1008, 22, 58, 28);

    const int X = 694, W = 372;
    juce::ignoreUnused (W);

    int x = X;
    auto place = [&] (juce::Component& c, int w, int y, int h) { c.setBounds (x, y, w, h); x += w + 6; };
    place (toolBrush, 70, 94, 28);
    place (toolEraser, 78, 94, 28);
    place (toolSmooth, 70, 94, 28);
    place (gridBtn, 66, 94, 28);
    place (undoBtn, 64, 94, 28);

    const int sw = (372 - 7 * 4) / 8;
    for (int i = 0; i < kNumSlots; ++i)
        slotBtn[i].setBounds (X + i * (sw + 4), 150, sw, 28);
    x = X;
    place (randomAllBtn, 112, 184, 28);
    place (randomRingBtn, 82, 184, 28);
    place (clearRingBtn, 90, 184, 28);
    place (midiBtn, 70, 184, 28);

    hand.setBounds ({ X, 236, 96, 96 });
    inkAmt.setBounds ({ X + 100, 244, 76, 86 });

    const int tw = (372 - 3 * 4) / 4;
    for (int r = 0; r < kNumRings; ++r)
        ringTab[r].setBounds (X + (r % 4) * (tw + 4), 358 + (r / 4) * 28, tw, 24);

    steps.setBounds ({ X, 418, 72, 86 });
    rot.setBounds ({ X + 76, 418, 72, 86 });
    rateBox.setBounds (X + 156, 434, 128, 26);
    dirBox.setBounds (X + 156, 468, 128, 26);
    muteBtn.setBounds (X + 290, 434, 82, 26);
    auditionBtn.setBounds (X + 290, 468, 82, 26);

    InkKnob* sound[] = { &pitch, &decay, &color, &level, &pan };
    for (int i = 0; i < 5; ++i)
        sound[i]->setBounds ({ X + i * 75, 532, 72, 86 });

    InkKnob* bus[] = { &sat, &comp, &room, &out };
    for (int i = 0; i < 4; ++i)
        bus[i]->setBounds ({ X + i * 94, 646, 90, 86 });
}

void EnsoEditor::sectionTitle (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& text)
{
    g.setColour (Ink::moss);
    g.setFont (InkLook::uiFont (13.5f, true));
    g.drawText (text.toUpperCase(), r, juce::Justification::centredLeft);
    const int tw = juce::GlyphArrangement::getStringWidthInt (InkLook::uiFont (13.5f, true), text.toUpperCase());
    g.setColour (Ink::lichen.withAlpha (0.8f));
    g.fillRect ((float) r.getX() + (float) tw + 8.0f, (float) r.getCentreY(), 372.0f - (float) tw - 8.0f, 1.2f);
}

void EnsoEditor::paintContent (juce::Graphics& g)
{
    g.drawImageAt (paperBg, 0, 0);

    if (drybrush.isValid())
    {
        g.setOpacity (0.06f);
        g.drawImage (drybrush, juce::Rectangle<float> (880.0f, 560.0f, 240.0f, 213.0f));
        g.setOpacity (1.0f);
    }

    // ---- logo -------------------------------------------------------------------
    if (spiral.isValid())
    {
        g.setOpacity (0.12f);
        g.drawImage (spiral, juce::Rectangle<float> (150.0f, -18.0f, 120.0f, 150.0f));
        g.setOpacity (1.0f);
    }
    drawBrushArc (g, { 42.0f, 37.0f }, 22.0f, 0.06f, 0.93f, 9.0f, 0xe1150u, Ink::ink, 0.28f);
    g.setColour (Ink::ink);
    g.setFont (InkLook::uiFont (40.0f, true));
    g.drawText (u8 ("ENS\xc5\x8c"), 76, 6, 200, 46, juce::Justification::centredLeft);
    g.setColour (Ink::moss);
    g.setFont (InkLook::uiFont (12.5f));
    g.drawText (u8 ("Pinselstrich-Drum-Machine \xc2\xb7 trockenmoos"), 78, 48, 320, 16, juce::Justification::centredLeft);
    g.setColour (Ink::pencil);
    g.setFont (InkLook::uiFont (11.5f));
    g.drawText ("v" ENSO_VERSION_STRING, 330, 48, 60, 16, juce::Justification::centredLeft);

    g.setColour (Ink::moss);
    g.setFont (InkLook::uiFont (12.0f, true));
    g.drawText ("PRESET", 548, 22, 60, 28, juce::Justification::centredRight);

    // divider (pencil)
    g.setColour (Ink::pencil.withAlpha (0.5f));
    g.drawLine (684.0f, 76.0f, 685.5f, 740.0f, 0.8f);

    const int X = 694;
    sectionTitle (g, { X, 74, 372, 16 }, "Werkzeug");
    sectionTitle (g, { X, 130, 372, 16 }, "Muster");
    sectionTitle (g, { X, 220, 372, 16 }, "Hand");
    sectionTitle (g, { X, 338, 372, 16 }, "Ring");
    sectionTitle (g, { X, 512, 372, 16 }, u8 ("Klang \xc2\xb7 ") + voiceNames()[selectedRing] + " (" + voiceRoles()[selectedRing] + ")");
    sectionTitle (g, { X, 626, 372, 16 }, "Bus");

    // short guide next to the hand knobs
    g.setColour (Ink::inkSoft);
    g.setFont (InkLook::uiFont (11.5f));
    const juce::String help[] = {
        u8 ("Ziehen = Pinselstrich \xc2\xb7 langsam = kr\xc3\xa4" "ftig"),
        u8 ("St\xc3\xa4rke = Anschlag \xc2\xb7 L\xc3\xbc" "cke = Pause"),
        u8 ("Vom Ring abweichen = Timing"),
        u8 ("Shift = zart \xc2\xb7 Rechtsklick = radieren"),
        u8 ("Mausrad auf Schritt = Anschlag"),
        u8 ("Kreismitte = Stimme h\xc3\xb6ren"),
    };
    for (int i = 0; i < 6; ++i)
        g.drawText (help[i], X + 184, 244 + i * 15, 190, 15, juce::Justification::centredLeft);

    // footer
    g.setColour (Ink::pencil);
    g.setFont (InkLook::uiFont (11.0f));
    g.drawText (u8 ("v" ENSO_VERSION_STRING " \xc2\xb7 trockenmoos audio plugins \xc2\xb7 MIDI: C1\xe2\x80\x93G1 Stimmen, C0\xe2\x80\x93G0 / Program Change Muster \xc2\xb7 12 Uhr = Taktanfang"),
                14, 740, 664, 16, juce::Justification::centredLeft);
}

void EnsoEditor::selectRing (int r)
{
    r = juce::jlimit (0, kNumRings - 1, r);
    if (r == selectedRing) return;
    selectedRing = r;
    canvas.setSelectedRing (r);
    ringTab[r].setToggleState (true, juce::dontSendNotification);

    stepsA.reset(); rotA.reset(); rateA.reset(); dirA.reset(); muteA.reset();
    pitchA.reset(); decayA.reset(); colorA.reset(); levelA.reset(); panA.reset();

    stepsA = std::make_unique<SA> (proc.apvts, ID::ring (r, "steps"), steps.slider);
    rotA   = std::make_unique<SA> (proc.apvts, ID::ring (r, "rot"),   rot.slider);
    rateA  = std::make_unique<CA> (proc.apvts, ID::ring (r, "rate"),  rateBox);
    dirA   = std::make_unique<CA> (proc.apvts, ID::ring (r, "dir"),   dirBox);
    muteA  = std::make_unique<BA> (proc.apvts, ID::ring (r, "mute"),  muteBtn);
    pitchA = std::make_unique<SA> (proc.apvts, ID::voice (r, "pitch"), pitch.slider);
    decayA = std::make_unique<SA> (proc.apvts, ID::voice (r, "decay"), decay.slider);
    colorA = std::make_unique<SA> (proc.apvts, ID::voice (r, "color"), color.slider);
    levelA = std::make_unique<SA> (proc.apvts, ID::voice (r, "level"), level.slider);
    panA   = std::make_unique<SA> (proc.apvts, ID::voice (r, "pan"),   pan.slider);
    content.repaint();
}

void EnsoEditor::timerCallback()
{
    const int slot = proc.getCurrentSlot();
    for (int i = 0; i < kNumSlots; ++i)
        if (slotBtn[i].getToggleState() != (i == slot))
            slotBtn[i].setToggleState (i == slot, juce::dontSendNotification);
    undoBtn.setEnabled (canvas.canUndo());
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
}

void EnsoEditor::showSlotMenu (int slot)
{
    juce::PopupMenu m;
    m.addSectionHeader ("Muster " + juce::String (slot + 1));
    m.addItem (1, "Kopieren");
    m.addItem (2, u8 ("Einf\xc3\xbcgen"), clipboard != nullptr);
    m.addItem (3, "Leeren");
    m.addItem (4, u8 ("Zufalls-Ens\xc5\x8d"));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&slotBtn[slot]),
                     [this, slot] (int res)
    {
        if (res == 1) clipboard = std::make_unique<Pattern> (proc.getPattern (slot));
        else if (res == 2 && clipboard) proc.setPattern (slot, *clipboard);
        else if (res == 3) proc.setPattern (slot, Pattern {});
        else if (res == 4)
            for (int r = 0; r < kNumRings; ++r) proc.randomiseRing (r, slot);
    });
}

static juce::File presetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("trockenmoos").getChildFile ("ENSO");
    d.createDirectory();
    return d;
}

void EnsoEditor::savePreset()
{
    chooser = std::make_unique<juce::FileChooser> (u8 ("ENS\xc5\x8c-Preset sichern"), presetDir().getChildFile (u8 ("Mein Ens\xc5\x8d.enso")), "*.enso");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f == juce::File()) return;
        proc.saveUserPreset (f.withFileExtension ("enso"));
    });
}

void EnsoEditor::loadPreset()
{
    chooser = std::make_unique<juce::FileChooser> (u8 ("ENS\xc5\x8c-Preset laden"), presetDir(), "*.enso");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f.existsAsFile()) proc.loadUserPreset (f);
    });
}

juce::File EnsoEditor::exportMidiTemp()
{
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory)
                 .getChildFile ("ENSO Muster " + juce::String (proc.getCurrentSlot() + 1) + ".mid");
    writePatternMidi (proc, 4, f);
    return f;
}

void EnsoEditor::exportMidiDialog()
{
    chooser = std::make_unique<juce::FileChooser> ("MIDI exportieren",
                  presetDir().getChildFile ("ENSO Muster " + juce::String (proc.getCurrentSlot() + 1) + ".mid"), "*.mid");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f == juce::File()) return;
        writePatternMidi (proc, 4, f.withFileExtension ("mid"));
    });
}
