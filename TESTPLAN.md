# TESTPLAN – AYJAX NIGHT (alle 8 Schritte)

Alle Tests laufen ohne Oberfläche im Programm `NightTests` (Quelltext in `Tests/`). Rückgabewert 0 = alles grün.
Letzte Läufe mit allen Messwerten:

| Datei | Inhalt | Ergebnis |
|---|---|---|
| `Docs/Testlauf.txt` | Audio, Zustand, Layer, Effekte, Spielhilfen, MIDI Learn, IDEA, Presets, Rechenzeit | 592 Prüfungen, 0 Fehler |
| `Docs/Testlauf-Hoerproben.txt` | 82 Presets × 9 Fassungen = 738 WAV, jede einzeln geprüft | 4429 Prüfungen, 0 Fehler |
| `Docs/Testlauf-Oberflaeche.txt` | 9 Bildschirmfotos (`Docs/Screenshots`), Layout, Zeichenzeit | 20 Prüfungen, 0 Fehler |
| `Docs/Testlauf-Host.txt` | das fertig gebaute VST3 von außen, geladen wie in einer DAW (`NightHostCheck`) | 33 Prüfungen, 0 Fehler |

## Getestet (automatisch)

| Bereich | Was | Ergebnis |
|---|---|---|
| Stimmen/MIDI | jedes der 82 Presets: Note an/aus, NaN/Inf, Pegel, **Stille nach dem Ausklingen**, keine Hänger | grün |
| | 16 gehaltene + 8 neue Noten (Stehlen), Pedal, gleiche Taste neu, Pitch Bend, All Notes/Sound Off: **Knack-Maß** | BELL 5.8, PLUCK 8.6 (Grenze 9 / 14) |
| | Mono, Legato, Glide, Neuanschlag im Ausklingen | Knack-Maß 4.1 / 5.1 |
| | 2000 Zufallsnoten mit Pedal und Moduswechsel: höchstens 16 Stimmen, keine Hänger | grün |
| Stimmung | A4 = 440 Hz, Tune ±, Oktave ±, Detune, E1, C7, C8 – **alle vier Engines** (Spektrum, 5.5-s-Fenster) | Fehler ≤ 0.4 ct (AIR: Schwerpunkt der drei Chorstimmen) |
| Aliasing | BELL bis C8 (Energie abseits der FM-Teiltöne) | ≤ −71 dB |
| | PAD (Säge, Puls) und AIR (Vokal A/U) bis G7, 48 kHz gegen 192-kHz-Referenz | keine fremden Spitzen |
| | Tape-Stufe gegen ideale 16x-FIR-Referenz | ≤ −130 dB ohne CRUSH, ≤ −55 dB mit CRUSH (gewollte Bit-Verzerrung) |
| Layer | jede Engine auf A und B klingt; beide aus = Stille; A+B = 1 Stimme pro Note, +3 dB | grün |
| | PAD Unison 0 % mono, 100 % breit und monotauglich (Seite/Mitte −7 dB); AIR Vokal A→U dunkler (858 → 340 Hz) | grün |
| Effekte | Delay synchron 1/4 und 1/8. bei 120 BPM, frei 260 ms, **Host-Tempo 90 BPM**: Echo-Zeit gemessen | auf 0.4 ms genau |
| | LFO 2 Rechteck 1/8 bei 120 BPM: Periode 250 ms; LFO 1 bewegt den Filter (34 dB) | grün |
| | jeder Effekt (Tape, Wobble, Chorus, Delay, Hall, Shimmer, Reverse): **aus = bitgleich unverändert**, an = wirkt | grün |
| | **alles am Anschlag** (Delay-Rückkopplung 95 %, Shimmer und Reverse 100 %, Hall 20 s, alle Makros 100 %), 60 s | begrenzt (−0.09 dBFS), klingt aus auf −115 dB |
| | Effekte während des Spielens ein-/ausschalten | kein Sprung über dem normalen Signal |
| Spielhilfen | Scale Lock (alle 10 Skalen × 12 Tonarten × 128 Noten): landet in der Skala, höchstens 2 Halbtöne weg | grün |
| | Akkorde: richtige Stimmenzahl, keine Hänger, gemeinsame Töne zweier Akkorde | grün |
| | Strum 120 ms: Akkordtöne nach 0 / 120 / 240 / 360 ms; Humanize: Einsätze streuen 16 ms, Stimmung ≤ 9 ct | grün |
| MIDI | MIDI Learn: lernen, steuern (0…127 = Min…Max), umlernen, Pedal nie lernbar, im Projekt gespeichert, vergessen, abbrechen | grün |
| | Modulationsrad und Aftertouch öffnen MOOD | grün |
| IDEA | 2160 Melodien (3 Stile × 3 Dichten × 2 Längen × 10 Skalen × 12 Seeds): alle Töne in der Skala, einstimmig, gültige Längen, Ende auf dem Grundton | 0 Fehler |
| | Dichte wirkt (LOW 1–2, MID 2–4, HIGH 3–7 Noten pro Takt); Motiv wiederholt sich (40 von 40) | grün |
| | Neu würfeln mit gesperrtem Rhythmus / gesperrten Tönen | grün |
| | MIDI-Datei (960 Ticks/Viertel, Tempo) hin und zurück identisch; im Projekt gespeichert | grün |
| | Vorspielen im Song-Tempo (Host-Takt): Töne bei 4 und 1004 ms (erwartet 0 / 1000), Stopp ohne Hänger | grün |
| Presets | 82 Werkspresets (Bells 14, Plucks 14, Pads 14, Air 13, Layers 14, Leads 13), Namen eindeutig, keine Künstler-/Markennamen | grün |
| | alle Presets klingen bei allen Makros 0 % und 100 % | grün |
| | eigene Presets: speichern (nicht unbemerkt überschreiben), laden (alle Werte + Makro-Tabelle gleich), umbenennen, löschen, Favoriten, kaputte Datei übersprungen | grün |
| | Pfeiltasten: alle 82 Presets und zurück zum ersten | grün |
| | **Preset-Wechsel während Töne klingen**: nach 16 ms aktiv, kein Sprung über dem normalen Signal | grün |
| | Preset-Wechsel lässt Skala, Akkord und IDEA-Einstellungen in Ruhe | grün |
| Parameter | alle auf Minimum / Maximum; 2 × 3750 Blöcke mit zufälligen Werten und Noten; Makros durchfahren | keine NaN, keine Übersteuerung, kein Gleichanteil |
| Puffer/Raten | 1, 7, 64, 512, 4096 Proben × 44.1/48/96/192 kHz: gleicher Pegel, Wechsel im Betrieb, Mono-Ausgang | grün |
| Zustand | speichern → laden: alle Parameter, Makro-Tabelle, MIDI-Learn, IDEA, Preset-Name, **identischer Klang** | Abweichung 0 |
| | alte Zustände aus Schritt 1 (Version 1 und 2) laden und klingen wie damals (Layer B aus, neue Effekte neutral) | grün |
| | Müll-Daten, fremder Zustand, unbekannte Einträge: kein Absturz | grün |
| Rechenzeit | 48 kHz / 512, alle Effekte an, schlechtestes Preset je Kategorie, 8 / 16 Stimmen | Bells 3.7 / 4.7 %, Plucks 2.0 / 2.7 %, Pads 2.6 / 3.9 %, Air 2.8 / 4.1 %, Layers 3.7 / 6.2 %, Leads (einstimmig) 1.7 % eines Kerns (Ziel 5 % / 10 %; Messung schwankt ±1 %) |
| | Leerlauf (keine Note, Ausklang vorbei): Effekte schlafen | 0.05–0.08 % |
| Hörproben | 82 Presets × (Original + 4 Makros × min/max): Spitze, Lautheit, Aussetzer, Ausklang, Makro-Spanne | grün; alle Presets −20 LUFS (±0.5 LU) |
| Oberfläche | Standard, DETAIL MOD/FX, Layer A/B, AIR, Browser, 0.75x, 1.5x: nichts ragt heraus, keine Überlappung | 11 ms pro Bild (Software, Xvfb) |
| VST3 von außen | Instrument-Kennung (Instrument\|Synth), MIDI rein / kein MIDI raus, 0 Eingänge / Stereo, 123 automatisierbare Parameter, Klang bei 44.1/48/96 kHz × 64/512, Zustand über den Host, Oberfläche öffnet | grün |
| Code | eigener Code mit -Wall -Wextra -Wshadow -Wold-style-cast -Wdouble-promotion -Wnull-dereference u. a. | 0 Warnungen |

Zusätzlich selbst geprüft: Spektrogramme ausgewählter Hörproben (`Tools/analyze.py`) – Glide und Vibrato sichtbar,
keine Spiegelfrequenzen, sauberer Ausklang. Standalone startet unter Linux (Xvfb) und läuft ohne Absturz.

## Nicht getestet

- **Echtes FL Studio und andere DAWs** (Windows/Mac). Unter Linux lädt ein eigener JUCE-Host das VST3 –
  das ersetzt keine echte DAW. pluginval läuft in den Workflows (GitHub Actions) mit, nicht hier.
- **macOS** (AU) und **Windows-Build** selbst – Workflows mitgeliefert, hier nicht ausgeführt. MSVC kann
  Warnungen zeigen, die GCC nicht kennt.
- **Drag & Drop der MIDI-Melodie in eine DAW** – die Datei wird geprüft, das Ziehen selbst nur mit einer echten DAW.
- Mit echtem MIDI-Keyboard / Controller (MIDI Learn ist mit simulierten CC-Nachrichten getestet), echtem Audiogerät,
  hochauflösendem Bildschirm (nur simuliert über Skalierung).
- **Klang mit Ohren** – nur gemessen. Deshalb die Hörproben.
