# TESTPLAN – AYJAX NIGHT (v2, Ambient Trap)

Alle Tests laufen ohne Oberfläche im Programm `NightTests` (Quelltext in `Tests/`). Rückgabewert 0 = alles grün.

| Datei | Inhalt | Ergebnis |
|---|---|---|
| `Docs/Testlauf.txt` | Audio, Zustand, Layer, Effekte, Spielhilfen, MIDI Learn, v2 (BLEND, KEYS, VOX, GRAIN, ATMOS, Suche), Presets, Rechenzeit | 871 Prüfungen, 0 Fehler |
| `Docs/Testlauf-Hoerproben.txt` | 136 Presets × 9 Fassungen = 1224 WAV, jede einzeln geprüft | 7345 Prüfungen, 0 Fehler |
| `Docs/Testlauf-Oberflaeche.txt` | 11 Bildschirmfotos (`Docs/Screenshots`), Layout, Zeichenzeit | 24 Prüfungen, 0 Fehler |
| `Docs/Testlauf-Host.txt` | das fertige VST3 von außen, geladen wie in einer DAW (`NightHostCheck`) | 33 Prüfungen, 0 Fehler |

## Neu in v2 (automatisch geprüft)

| Bereich | Was | Ergebnis |
|---|---|---|
| KEYS | Stimmung A4, Tune ±, Oktave ±, Detune, E1, C8 | ≤ 0.3 ct |
| | Spreizung wie beim Flügel: 8. Teilton bei C2 höher als 8 × Grundton, Grundton exakt | +1.7 ct / 0.00 ct |
| | gehalten: klingt langsam aus; losgelassen: Dämpfer; mit Haltepedal: klingt weiter | −21 dB in 3 s / −200 dB in 0.6 s / −14 dB in 0.6 s |
| | Spiegelfrequenzen bis G7, TONE 0 und 100 % (48 kHz gegen 192 kHz) | keine |
| VOX | Stimmung (Schwerpunkt) | ≤ 0.1 ct |
| | Vokal AH → OO dunkler, FORMANT hoch heller, SYLLABLE beginnt mit Hauch-Konsonant | 647 → 270 Hz, 647 → 859 Hz, +9.7 dB Höhen |
| | Spiegelfrequenzen bis G7 | keine |
| GRAIN | SPREAD 0 % bleibt auf dem Ton, 30 % bringt Oktaven; keine Körner unter 70 Hz (Platz für die 808) | grün |
| | Stimmung (Schwerpunkt der Kornwolke) | ≤ 4 ct (Grenze 5 ct: kurze Körner haben ein breites Spektrum, jedes Korn selbst ist exakt) |
| | Spiegelfrequenzen bis G7, SPREAD 0 und 100 % | keine |
| BLEND | 0 % = nur A, 100 % = nur B, 50 % = beide voll (gegen Einzel-Renderings) | Abweichung < −130 dB |
| ATMOS | AUS = bitgleich unverändert; VINYL, RAIN, WIND, TAPE, STATIC hörbar beim Spielen, nach dem Loslassen still | grün |
| Suche | Preset-Suche: „rain“ 7 Treffer, „keys piano“ 3, Unsinn 0 | grün |
| Zustand | Version 4 (BLEND, ATMOS, neue Engines) kommt zurück; Projekt aus v1 (Version 3, mit IDEA) lädt: Werte und MIDI Learn da, BLEND Mitte, ATMOS aus, IDEA verworfen; Version 1 und 2 laden wie bisher | grün |
| Presets | 136 Werkspresets (Keys 14, Pads 14, Vox 14, Textures 14, Bells 14, Plucks 14, Air 13, Layers 14, Leads 13, Future 12), Namen eindeutig, keine Künstler-/Markennamen, alle bei Makros 0/100 % hörbar, alle −20 LUFS (±0.5 LU) | grün |
| Oberfläche | Hauptseite mit allen Engines, EDIT (3 Seiten), Browser, 0.75x / 1.5x: nichts ragt heraus, keine Überlappung, Regler bleiben in ihrer Karte | 12 ms pro Bild |
| VST3 von außen | Instrument, MIDI rein, 0 Eingänge / Stereo, 141 automatisierbare Parameter, Klang bei 44.1/48/96 kHz × 64/512, Zustand über den Host, Oberfläche öffnet | grün |

## Weiterhin geprüft (wie in v1)

Stimmen/MIDI (Knack-Maß BELL 5.8, PLUCK 8.6 bei Grenze 9/14), 2000 Zufallsnoten ohne Hänger, Stimmung BELL/PLUCK/PAD/AIR ≤ 0.4 ct,
Aliasing BELL/PAD/AIR/Tape, Delay-Timing auf 0.4 ms (auch im Host-Tempo), LFO-Periode, jeder Effekt aus = bitgleich, alles am Anschlag
stabil, Scale Lock (alle Skalen × Tonarten × Noten), Akkorde, Strum, Humanize, MIDI Learn, Preset-Wechsel ohne Knacken (16 ms),
eigene Presets speichern/umbenennen/löschen/Favoriten, Parameter-Zufall, Puffergrößen 1…4096 × 44.1…192 kHz.

Rechenzeit (48 kHz / 512, alle Effekte an, schlechtestes Preset je Gruppe, ein Kern):

| Gruppe | 8 Stimmen | 16 Stimmen |
|---|---|---|
| Keys | 3.9 % | 6.7 % |
| Pads | 3.0 % | 4.0 % |
| Vox | 4.0 % | 7.1 % |
| Textures | 4.4 % | 7.4 % |
| Bells | 3.4 % | 4.5 % |
| Plucks | 2.4 % | 2.8 % |
| Air | 3.3 % | 5.4 % |
| Layers | 4.2 % | 7.6 % |
| Leads (einstimmig) | 1.6 % | 1.8 % |
| Future | 4.9 % | 8.0 % |

Ziel 5 % / 10 % – eingehalten. Presets mit zwei Engines liegen bei 8 Stimmen nah an 5 %; die Messung schwankt hier um etwa ±1 %.
Wenn nichts klingt, schlafen Effekte und ATMOS.

Zusätzlich selbst geprüft: Spektrogramme ausgewählter Hörproben (`Tools/analyze.py`) – KEYS mit gespreizten, unterschiedlich schnell
abklingenden Teiltönen, VOX ohne Pumpen bei hohen Tönen, GRAIN ohne Sub-Bass. Standalone startet unter Linux (Xvfb).

## Nicht getestet

- **Echtes FL Studio und andere DAWs** (Windows/Mac). Der Windows-Workflow baut, testet, prüft das VST3 von außen und lässt pluginval laufen.
- **macOS** (AU) – Workflow mitgeliefert, von Hand zu starten.
- Mit echtem MIDI-Keyboard / Controller (MIDI Learn ist mit simulierten CC-Nachrichten getestet), hochauflösendem Bildschirm.
- **Klang mit Ohren** – nur gemessen. Ob KEYS wie ein Klavier und VOX wie Vocal Chops klingen, entscheiden die Hörproben.
