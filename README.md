# ENSŌ — Pinselstrich-Drum-Machine

**trockenmoos audio plugins** · VST3 für Windows, macOS (Apple-Chip & Intel) und Linux · Version 1.0.0

ENSŌ ist eine kreisförmige Drum Machine, benannt nach dem Zen-Kreis, der in einem einzigen Pinselzug
gemalt wird und nie perfekt ist. Jede Stimme ist ein Ring, den man mit der Maus wie mit einem Pinsel zieht:

- **Strichstärke = Anschlag.** Kräftige Tusche spielt laut, ein dünner, trockener Strich leise.
- **Lücke im Strich = Pause.**
- **Handschrift = Groove.** Weicht die Hand vom Ring ab, zittert oder dünnt der Strich aus, verschiebt
  sich der Schlag minimal nach vorn oder hinten. Der Groove entsteht aus der Handschrift, nicht aus
  einem Swing-Regler.

Teil der Tusche-Familie mit BÜTTEN, KASURE, AUSBLUTEN und FASER. Die Oberfläche ist nach den
Tuschezeichnungen von trockenmoos gestaltet (Scans im Hintergrund).

## Malen

| Aktion | Wirkung |
|---|---|
| Ring entlang ziehen | Pinselstrich. Langsam = kräftig (laut), schnell = dünn (leise) |
| Shift + ziehen | zarter Strich (Ghost Notes) |
| Rechtsklick + ziehen | radieren |
| vom Ring nach innen/außen abweichen | Schlag kommt früher/später (wirkt mit **Handschrift**) |
| Mausrad über einem Schritt | Anschlag dieses Schritts lauter/leiser |
| Klick in die Kreismitte | gewählte Stimme anhören |
| Grafiktablett | Stiftdruck wird als Pinseldruck verwendet |

**Werkzeuge:** Pinsel · Radierer · Glätten (gleichmäßigere Stärke, weniger Zittern) ·
**Raster** (Klick auf einen Schritt setzt bzw. löscht einen sauberen Tupfer) · Zurück (Undo).

**Tusche** bestimmt, wie viel Tusche der Pinsel trägt (maximale Strichstärke).
**Handschrift** (0–100) bestimmt, wie stark die Unregelmäßigkeiten des Strichs Timing und Dynamik
beeinflussen: 0 = exakt im Raster, 100 = sehr lebendig.

Die grünen Punkte außen am gewählten Ring zeigen, wo die Schläge mit der aktuellen Handschrift
wirklich landen. 12 Uhr ist immer der Taktanfang.

## Sequencer

- 8 Ringe (Stimmen), jeder mit eigener Schrittzahl (1–32) → Polyrhythmen
- **Teiler:** 1/32, 1/16T, 1/16, 1/8T, 1/8, 1/4 – oder *Kreis = 1 Takt* bzw. *Kreis = 2 Takte*
  (dann teilt der Ring einen Takt in seine Schrittzahl, z. B. 5 gegen 4)
- **Drehen** verschiebt das Muster, **Richtung**: Rechts, Links, Pendel
- **Stumm** pro Ring
- **Zufalls-Ensō** malt jedem Ring einen neuen Strich (passend zur Rolle der Stimme), **Ring neu** nur dem gewählten
- Läuft synchron zum Host-Tempo, sobald die DAW spielt
- **8 Musterplätze**; Rechtsklick auf einen Platz: Kopieren / Einfügen / Leeren / Zufalls-Ensō
- **MIDI ⇣**: Muster (4 Takte, inkl. Handschrift) direkt in Ableton ziehen – oder klicken zum Speichern als .mid

## Klänge (komplett synthetisch)

| Ring | Stimme | Rolle | MIDI-Note |
|---|---|---|---|
| 1 | Tischplatte | Kick | C1 (36) |
| 2 | Papier (gespannt) | Snare | C#1 (37) |
| 3 | Tropfen tief (Wassertropfen im Topf) | Tom | D1 (38) |
| 4 | Tropfen hoch | Tom | D#1 (39) |
| 5 | Pinselstiel auf Holz | Rim / Clave | E1 (40) |
| 6 | Tuschestein am Reibstein | Shaker / Hi-Hat | F1 (41) |
| 7 | Papierrascheln | Becken / Noise | F#1 (42) |
| 8 | Wasserschale | Schale | G1 (43) |

Pro Stimme: Tonhöhe, Abklingen, Material (Klangfarbe), Lautstärke, Panorama.
Bus auf der Summe: Sättigung → Kompressor → Raum → Ausgang.

**Einzelausgänge:** Neben der Stereo-Summe hat jede Stimme einen eigenen Stereo-Ausgang
(trocken, ohne Bus-Effekte). In Ableton: in einer Audiospur bei *Audio From* ENSO wählen und darunter die Stimme.
Die Summe spielt immer alle Stimmen – wer einzeln mischt, schaltet die Summe stumm.

**MIDI-Steuerung:**
- C1–G1 (36–43) spielen die Stimmen direkt (auch ohne laufenden Transport)
- C0–G0 (24–31) oder Program Change 0–7 wechseln den Musterplatz – beim nächsten Taktanfang

## Presets „by trockenmoos“

Erster Strich · Zen-Garten · Tuschestein Shuffle · Vier gegen Fünf · Regen auf Papier ·
Atelier bei Nacht · Trockener Pinsel · Pendel · Kalligraphie Breakbeat · Sumi Techno ·
Wasserschale · Leeres Blatt

Jedes Preset füllt alle 8 Musterplätze: Platz 1 ist das Original, 2–8 sind Variationen, die immer
etwas freier werden. Eigene Presets lassen sich mit **Sichern/Laden** als `.enso`-Datei speichern
(Standardordner: Dokumente/trockenmoos/ENSO). Der Zustand wird auch mit dem Live-Set gespeichert.

## Installation

Die ZIP-Datei für dein System von der [Releases-Seite](https://github.com/trockenmoos-droid/enso/releases)
(oder unter *Actions* → letzter Build → *Artifacts*) laden und `ENSO.vst3` kopieren nach:

- **Windows:** `C:\Program Files\Common Files\VST3\`
- **macOS:** `~/Library/Audio/Plug-Ins/VST3/` – das Plugin ist nicht notarisiert. Falls macOS es blockiert,
  im Terminal einmal ausführen: `xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/ENSO.vst3`
- **Linux:** `~/.vst3/`

Dann in der DAW nach Plugins suchen lassen (Ableton: Einstellungen → Plug-ins → Erneut scannen).
ENSŌ erscheint unter *trockenmoos* als Instrument.

## Selbst bauen

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target ENSO_VST3
```

JUCE 8.0.15 wird automatisch geladen (oder lokal mit `-DJUCE_DIR=/pfad/zu/JUCE`).
Mit `-DENSO_BUILD_RENDER_TEST=ON` entsteht ein Offline-Test, der alle Presets als WAV rendert
und Zustand, MIDI-Export, Einzelausgänge und Oberfläche prüft.

## Hinweis zur Entstehung

Idee, Konzept, Klangvorstellung, Tuschezeichnungen und Tests: trockenmoos.
Der Code entstand vollständig mit Claude (KI, Anthropic).

## Lizenz

Eigener Code: MIT (siehe `LICENSE`). Gebaut mit [JUCE](https://juce.com) (eigene Lizenzbedingungen).
VST ist eine Marke der Steinberg Media Technologies GmbH.
