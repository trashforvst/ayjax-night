# TESTPLAN – AYJAX NIGHT (v5, Klangqualität, IDEA, BODY)

Alle Tests laufen ohne Oberfläche im Programm `NightTests` (Quelltext in `Tests/`). Rückgabewert 0 = alles grün.

| Datei | Inhalt | Ergebnis |
|---|---|---|
| `Docs/Testlauf.txt` | Audio, Zustand, Layer, Effekte, Spielhilfen, MIDI Learn, v2, v3, Klänge, ARP, PUMP, VIBRATO, weiche Presets, Klangqualität, BODY, IDEA, Ähnlichkeit, Presets | 1327 Prüfungen, 0 Fehler (ohne Rechenzeit, siehe unten) |
| `Docs/Qualitaet.txt` | Klangqualität jedes Presets als Tabelle (`NightTests --quality`), Regeln in `Docs/SOUNDDESIGN.md` | 446 Prüfungen, 0 Fehler |
| `Docs/Aehnlichkeit.txt` / `.csv` | Klang-Abstand jedes Presets zum nächsten anderen, auch gedreht (`NightTests --similarity`) | 93 Prüfungen, 0 Fehler |
| `Docs/Pegel.txt` | Lautheit aller 46 Presets | alle −20 LUFS ±0.5 |
| `Docs/Testlauf-Oberflaeche.txt` | 17 Bildschirmfotos (`Docs/Screenshots`, davon 3 mit IDEA, 2 mit BODY), Layout, abgeschnittene Texte, Zeichenzeit | 37 Prüfungen, 0 Fehler |
| `Docs/IDEA_REPORT.md` | IDEA-Bericht: 48.000 Ideen (`NightTests --idea-report`) | siehe Bericht |
| `Docs/Testlauf-Host.txt` | das fertige VST3 von außen, geladen wie in einer DAW (`NightHostCheck`) | 33 Prüfungen, 0 Fehler |

## Neu: BODY – vier akustische Instrumente (25.12.2026)

| Bereich | Was | Ergebnis |
|---|---|---|
| Stimmung | alle vier bei LIFE 0 unter 1 Cent; BODY E1–C8 unter 0,1 Cent | grün |
| Spiegelfrequenzen | Noten 84/96/103, TONE 0 und 100 % | unter −139 dB |
| Gleichmäßigkeit | A2–E5 chromatisch, Sprung unter 6 dB, Spanne unter 12 dB | grün |
| Verhalten | NYLON klingt aus, die anderen halten; nach dem Loslassen still; zwei Hörner löschen sich nicht aus | grün |
| Presets | 4 neu (Midnight Nylon, Shadow Cello, Smoke Reed, Amber Horns): Qualität, −20 LUFS, keine Doppelten unter 46 Presets und 50 Klängen, auch gedreht | grün |
| Rechenzeit | Amber Horns (aufwendigstes Preset): Bestwert 4,8 % (8 Stimmen), 7,4 % (16 Stimmen) | knapp unter der Grenze; auf ausgelastetem Rechner misst der Test auch bei alten Presets zu hoch |

## Neu: IDEA im Plugin – Vorschau, Bedienung, MIDI-Export (10.12.2026)

Nur die IDEA-Tests: `NightTests --idea` (136 Prüfungen, davon 65 neu für Schritte 3–7). Oberfläche: `xvfb-run -a NightTests --shots DIR`.

| Bereich | Was | Ergebnis |
|---|---|---|
| Sequencer, Zeit | Einsätze probengenau (Tick × 250 bei 120 BPM / 48 kHz), 140 BPM, 2,5 Takte = 23 Einsätze | grün |
| Sequencer, Blöcke | gleiche Ereignisse bei 512 und bei 37/1000/64/333/4096/1/129 Proben | grün |
| Sequencer, Loop | Loop-Grenze: Akkord endet und beginnt auf derselben Probe (aus vor an); Loop aus = ein Durchgang, dann Stopp | grün |
| Sequencer, Host | Start mitten im Takt holt klingende Töne nach; Sprung: alles aus, neu nachholen; neues Muster: nur noch neue Töne; Host-Stopp stoppt die Vorschau | grün |
| Hängende Töne | Stopp, Sprung, neues Muster; 4.000 Zufallsblöcke (Blockgröße, Tempo, Sprünge, Start/Stopp, Loop, Muster) – an/aus stimmt immer | grün |
| Bass-Slides | überlappen den nächsten Ton kurz (Legato), im Sequencer und im Export | grün |
| Sitzung | gleiche Idee wie der Kern; Sperren bei NEW IDEA; „nur Melodie/Bass/Akkorde neu“ ändert nur diesen Teil; Verlauf 30 mit Favoriten; Favorit ändern = neue Idee; Seeds eintippen (gültig/ungültig, vier Teile) | grün |
| Spuren | Oktave/Transponieren; Humanize klein (≤ 3 Ticks), wiederholbar, aus = Raster | grün |
| Zustand | Sitzung als ValueTree hin und zurück; Projekt speichern/laden (Idee, Verlauf, Optionen); altes Projekt (Version 7) lädt | grün |
| MIDI | Kopf Format 1, 4 Spuren, 96 Ticks; Rundreise schreiben/lesen: Spurnamen, Tempo, 4/4, alle Töne gleich; eine Spur einzeln; Drag-Datei gültig, alte Dateien aufgeräumt | grün |
| Vorschau | klingt; Hauptklang bekommt keine Vorschau-Noten; Host-Note und Vorschau gleichzeitig; nach Stopp keine Stimme, Ausgang still; eigener Patch; Host-Takt; Mono 44,1 kHz; Blöcke 1024 und 7 | grün |
| Oberfläche | IDEA bei 0,75×, 1,0×, 1,5×: nichts überlappt, nichts ragt hinaus, kein Text abgeschnitten (auch STOP und der längste Seed); NEW IDEA ändert den Seed im Feld | grün |

## Neu: 20 weitere Sounds (05.12.2026)

| Bereich | Was | Ergebnis |
|---|---|---|
| Presets | 20 neu (Tape Keys, Felt Choir, Angel Choir, Vocal Pad, Metal Dream, Pump Pad, Haunted Pad, Reverse Pad, Deep Drone, Night Arp, Round Pluck, Glitch Choir, Vox Chop, Whistle Lead, Acid Lead, Shift Lead, Square Lead, Growl Bass, Rubber Bass, Wobble Bass) | 42 Presets, 46 Klänge, alle verschieden (auch gedreht), Pegel −20 LUFS ±0.5 |
| Qualität | alle Regeln für 42 Presets | 446 Prüfungen, 0 Fehler |
| Delay | Eingang mit Hochpass 150 Hz (Echos machen den Bass nicht breit) | grün |
| Bass mono (Leads) | an der Melodie gemessen statt am Akkord | grün |

## Neu: nach dem Probehören (05.12.2026)

| Bereich | Was | Ergebnis |
|---|---|---|
| entfernt | Psych Tines, Warm Tines, Crystal Keys, Dark Pluck, Soft Bell, Emo Pluck, Glass Mallet, Breath Flute + 10 Klänge, die nur sie nutzten; Tests auf verbliebene Presets umgestellt | grün |
| korrigiert | Lucid Choir weniger Rauschen (Atem 25 → 8, Shimmer 12 → 6); Astral Lead ohne Vibrato | grün |
| neu (aggressiver) | Rage Lead, Reese Bass, Hard 808, Rust Pad, Square Stab, Dirty Organ; Dark Brass verworfen (zu nah an Trance Saws) | 22 Presets, 29 Klänge, alle verschieden, Qualität 235/235 |
| MOOD | eigene MOOD-Belegung pro Preset für Säge/Puls-Sounds (SHAPE nicht Richtung Puls) | alle klingen bei Makros 0 % und 100 % |

## Neu in v5: Klangqualität (automatisch geprüft)

Grundlage ist eine Recherche, wie professionelle Sounddesigner gute Klänge bauen (Regeln und Quellen in `Docs/SOUNDDESIGN.md`).
Jede Regel ist eine Messung über alle 24 Presets (`Tests/QualityTests.cpp`):

| Regel | Messung | Grenze |
|---|---|---|
| Bass mono | Seitensignal unter 110 Hz im Akkord mit Bass | ≤ −18 dB zur Mitte (Leads ohne Tiefen ausgenommen) |
| keine stechende Resonanz | Akkord in 6 Lagen gemittelt, 1/12-Oktav-Band gegen umliegende Oktave, 1.5–8 kHz | < 7.5 dB |
| Bewegung (Pads, Leads) | ein gehaltener Ton, 5.5 s, Streuung der Bandpegel ohne Verlauf | > 0.4 dB |
| Spitzen | True Peak (4-fach), voller Akkord, voller Anschlag; Gleichanteil | < 0 dBFS; < 0.002 |
| Lagen | Töne 36 / 60 / 84 | alle hörbar, ≤ 15 dB auseinander |
| Anschlag | fest gegen leise | ≥ 2 dB Pegel oder ≥ 2 dB mehr Höhen (Anteil über 1 kHz) |
| Modulationsrad | ganz auf (→ MOOD) | ≥ 2 dB mehr Höhen, ≥ 1.5 dB Pegel oder ≥ 3 dB Klangfarben-Änderung (Terzbänder, z. B. Resonanz-Sweep) |
| nicht dumpf | Anteil über 1 kHz im Akkord | > −48 dB |
| mono-tauglich | (L+R)/2 gegen Stereo-Pegel | > −4 dB (alle 0 … −1.1 dB) |
| auf dem Handy hörbar | Pegel durch Hochpass 300 Hz, 24 dB/Okt. (Bässe: Basslinie, Leads: Melodie) | > −20 dB (808 vorher −33, jetzt ca. −16) |

Gegenproben (damit die Messungen etwas taugen): eine starre Säge misst 0.12 dB Bewegung (durchgefallen), dieselbe mit Chorus und Drift
1.0 dB (bestanden), Filter-Resonanz 92 % bei 3 kHz misst knapp 8 dB Spitze (durchgefallen) – alle drei grün.

| Bereich | Was | Ergebnis |
|---|---|---|
| LOW CUT | Hochpass 12 dB/Okt. pro Layer, 20 Hz = aus (keine Rechenzeit) | über die Qualitäts- und Ähnlichkeitsprüfung |
| CLICK | Rauschband 1.5–7 kHz, ~3 ms, mit dem Anschlag lauter | über die Qualitätsprüfung (Night Organ, Glass Mallet, 808 …) |
| Bass mono | Seitensignal-Hochpass 24 dB/Okt. bei 140 Hz in der Ausgangsstufe | alle Presets ≤ −19 dB |
| analoge Toleranzen | Filter ±0.05 Okt., Hüllkurven ±4 % pro Stimme; Tonhöhe ±1.2 ct nur mit DRIFT PITCH | Stimmungstests (1 ct) weiter grün |
| AIR | dritter Formant Q 11 → 6, leiser: kein Pfeifen bei 2.7 kHz | Lucid Choir 8.0 → unter 7.5 dB |
| Begrenzer | weiche Kennlinie endet bei 0.94 (−0.5 dBFS) statt 0.99: Reserve für Zwischenwerte | True Peak aller Presets < 0 dBFS |
| CLICK | 4× lauter, 4 ms: Orgel-Tastenklick +11 dB über 2 kHz im Anschlag, E-Piano dezent | gemessen pro Preset |
| Presets | 9 neue (Crystal Keys, Night Organ, Particle Haze, Velvet Strings, Glass Mallet, Vowel Lead, Breath Flute, Silk Sub, Night 808), neue Gruppe BASS; 6 alte nach Messung korrigiert | 24 Presets, 31 Klänge, alle verschieden |

## Neu: weiche Sounds und VIBRATO

| Bereich | Was | Ergebnis |
|---|---|---|
| VIBRATO | 40 ct bei 5 Hz: nach dem Einsetzen ±41 ct, direkt nach dem Anschlag höchstens 2.6 ct (setzt verzögert ein) | grün |
| weich | Astral Lead, Psych Tines, Lucid Choir, Moonlit Pad: Anstieg ≥ 8 ms (kein harter Anschlag), Energie über 6 kHz < −25 dB | 14 … 750 ms; −29 … −77 dB |
| Presets | 15 Presets, 17 Klänge, alle verschieden (Presets ≥ 10 / gedreht ≥ 8; Klänge ≥ 8 / gedreht ≥ 6.5); ein „Warble Pad“ wieder entfernt, weil es nur ein bestehender Pad mit Effekt war | grün |

## Neu: ARP, PUMP und Trance-Sounds

| Bereich | Was | Ergebnis |
|---|---|---|
| ARP | UP, DOWN, UP/DOWN, PLAYED, 2 Oktaven: richtige Reihenfolge; erster Schritt sofort mit der Taste, dann genau alle 1/16 (6000 Samples bei 120 BPM); GATE 50 % = halber Schritt; Loslassen beendet sofort, keine hängenden Noten; im Host auf dem Raster der Songposition; aus = unverändert durch; im Plugin einzelne Anschläge | grün |
| PUMP | Pegel-Schwankung einer ruhigen Fläche: ohne < 3 dB, mit 80 % > 9 dB; 100 % ohne Knacken | grün |
| Presets | Trance Arp, Trance Saws, Emo Pluck dazu (12 Presets), alle verschieden (≥ 10, gedreht ≥ 8), Klänge Trance Pluck, Supersaw, Clean Pluck (14 Klänge, ≥ 8 / gedreht ≥ 6.5) | grün |
| Namen | keine Album- oder Künstlernamen (Test erweitert) | grün |

## Neu: wenige Presets in der Klangfarbe der Referenzen

| Bereich | Was | Ergebnis |
|---|---|---|
| Referenzen | Fingerabdrücke (25 Bänder, Breite, Wackeln, Rauschen) von zwei Referenz-Ausschnitten: Ambient-Synth-Loop und Type-Beat-Intro. Beide sehr dunkel (90 % der Energie unter 76 bzw. 269 Hz), fast mono (Seite −25 / −14 dB), kein Rauschen. Das alte Preset-Set lag bei Abstand 13 … 19 | `Tools/reference_prints.json` |
| Presets | 9 Presets, Klangfarbe automatisch angepasst: Abstand zur nächsten Referenz 5.3 … 9.5 (Soft Bell als heller Kontrast 11.8) | `fit_reference.py report` |
| | untereinander klar verschieden (≥ 10, gedreht ≥ 8), alle −20 LUFS, jede Datei geladen | grün |
| Klänge | 11 Klänge; jeder Sound jedes Presets steht in der Liste (die Karte zeigt nie „(own)“); trocken verglichen ≥ 8, gedreht ≥ 6.5 | grün |
| Gruppen | Keys, Pads, Plucks, Leads; alte Gruppen eigener Presets werden beim Laden zugeordnet | grün |

## Klänge statt Instrument-Umschalter (automatisch geprüft)

| Bereich | Was | Ergebnis |
|---|---|---|
| Klänge | 102 Kandidaten (jeder Layer jedes Werkspresets, ohne Effekte), davon 47 behalten, die sich klar unterscheiden: zwei Klänge ≥ 10, jeder Klang gedreht (drei Kartenregler, MOOD, SPACE je ±25 %) gegen jeden anderen ≥ 8 | 470 gedrehte Fassungen grün |
| | alle Dateien geladen, Namen eindeutig, jede Familie ≥ 3, alle −20 LUFS (±0.3) allein | grün |
| | Klang für Sound B wählen ändert nur Sound B (Effekte, Sound A bleiben); Werte übernommen; Name kommt mit dem Projekt zurück; Preset zeigt den Namen seines Klangs | grün |
| | zwei Bells im selben Preset klingen verschieden (das alte Problem: „BELL“ war immer dieselbe Bell) | grün |
| FORMANT | VOX heißt jetzt FORMANT (klingt nicht wie echte Stimme), Gruppe „Formant“; alte Presets/Projekte mit „VOX“/„Vox“ laden weiter | grün |

## Neu in v3 (automatisch geprüft)

| Bereich | Was | Ergebnis |
|---|---|---|
| Ähnlichkeit | jedes Preset spielt dieselbe Prüf-Phrase (Akkord, Melodie, Bass); Fingerabdruck aus Klangfarbe (24 Bänder × 3 Lagen), Verlauf (0.1 s), Bewegung (Lautstärke, Links/Rechts, Spektrum), Rauschanteil, Breite, Obertöne. Zwei Presets: Abstand ≥ 10. Jedes Preset ein Stück gedreht (XY-Feld 8 Richtungen, GRIT, MOTION, BLEND, alle Kartenregler, je ±25 %) gegen jedes andere: ≥ 8. Geeicht an alten Fast-Duplikaten (Abstand 3 … 8) und klar verschiedenen Klängen (11 … 20) | 1726 gedrehte Fassungen, kleinster Abstand 8.0; Presets untereinander ≥ 10.1 |
| | im normalen Testlauf 0.5 Toleranz (andere Compiler rechnen minimal anders); `--similarity` prüft die vollen Grenzen | grün |
| Presets | 94 Fast-Duplikate entfernt, 49 neue; 91 Presets, jede Datei wird geladen (Wert außerhalb des Bereichs = Fehler) | grün |
| TINE | Stimmung A4, Tune ±, Oktave ±, Detune, E1, C7, C8 | ≤ 0.04 ct |
| | Spiegelfrequenzen bis G7, BARK+TONE 0 und 100 % (48 gegen 192 kHz) | keine |
| | harter Anschlag mehr Obertöne, BARK lässt hart gespielte Töne bellen, Filzdämpfer | −20.5 → −10.5 → −0.5 dB; Dämpfer > 35 dB in 0.6 s |
| Würfel | setzt auch das XY-Feld: MOOD und SPACE zufällig zwischen 15 und 85 %, überall verteilt, sonst ändert sich nichts am Preset; nach dem Laden steht der Punkt dort; KEEP MACROS lässt das Feld in Ruhe | grün |
| Pitch-Hüllkurve | −12 st / 400 ms: Start eine Oktave tiefer, danach exakt; 0 = sofort richtig | 239 Hz → 440.0 Hz |
| WARP | alle 6 Effekte hörbar, ohne Übersteuern, klingen aus; Umschalten während des Spielens ohne Knacken | grün |
| | SHIFT 50 %: 440 Hz → links 546 Hz, rechts 334 Hz, Original −34 dB; RING: Seitenbänder 200/680 Hz, 440 Hz −50 dB | grün |
| | STUTTER 1/8 bei 120 BPM: zweites Stück wiederholt das erste, nach 3 Wiederholungen wieder frisch | grün |
| Oberfläche | TINE-Karte, PITCH ENVELOPE, WARP-Reihe; Absturz durch zu kleines Feld für 8 Engines gefunden und behoben | 24 Prüfungen |
| VST3 von außen | 157 automatisierbare Parameter | 33 Prüfungen |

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
| Suche | Preset-Suche: „rain“, „keys piano“, Unsinn 0 | grün |
| Zustand | Version 4 (BLEND, ATMOS, neue Engines) kommt zurück; Projekt aus v1 (Version 3, mit IDEA) lädt: Werte und MIDI Learn da, BLEND Mitte, ATMOS aus, IDEA verworfen; Version 1 und 2 laden wie bisher | grün |
| Presets | Namen eindeutig, keine Künstler-/Markennamen (auch keine Hersteller-/Modellnamen von E-Pianos), alle bei Makros 0/100 % hörbar, alle −20 LUFS (±0.5 LU) | grün |
| Oberfläche | Hauptseite mit allen Engines, EDIT (3 Seiten), Browser, 0.75x / 1.5x: nichts ragt heraus, keine Überlappung, Regler bleiben in ihrer Karte | 12 ms pro Bild |
| VST3 von außen | Instrument, MIDI rein, 0 Eingänge / Stereo, 157 automatisierbare Parameter, Klang bei 44.1/48/96 kHz × 64/512, Zustand über den Host, Oberfläche öffnet | grün |

## Weiterhin geprüft (wie in v1)

Stimmen/MIDI (Knack-Maß BELL 5.8, PLUCK 8.6 bei Grenze 9/14), 2000 Zufallsnoten ohne Hänger, Stimmung BELL/PLUCK/PAD/AIR ≤ 0.4 ct,
Aliasing BELL/PAD/AIR/Tape, Delay-Timing auf 0.4 ms (auch im Host-Tempo), LFO-Periode, jeder Effekt aus = bitgleich, alles am Anschlag
stabil, Scale Lock (alle Skalen × Tonarten × Noten), Akkorde, Strum, Humanize, MIDI Learn, Preset-Wechsel ohne Knacken (16 ms),
eigene Presets speichern/umbenennen/löschen/Favoriten, Parameter-Zufall, Puffergrößen 1…4096 × 44.1…192 kHz.

Rechenzeit (48 kHz / 512, alle Effekte an, schlechtestes Preset je Gruppe, ein Kern):

| Gruppe | 8 Stimmen | 16 Stimmen |
|---|---|---|
| Keys | 3.0 % | 4.8 % |
| Pads | 2.5 % | 4.0 % |
| Vox | 3.9 % | 4.8 % |
| Textures | 4.4 % | 7.5 % |
| Bells | 3.0 % | 4.8 % |
| Plucks | 2.0 % | 3.0 % |
| Air | 3.0 % | 4.5 % |
| Layers | 3.4 % | 5.5 % |
| Leads (einstimmig) | 1.7 % | 1.5 % |
| Future | 4.2 % | 8.2 % |

Ziel 5 % / 10 % – eingehalten. Presets mit zwei Engines liegen bei 8 Stimmen nah an 5 %; die Messung schwankt hier um etwa ±1 %.
Wenn nichts klingt, schlafen Effekte und ATMOS.

Zusätzlich selbst geprüft: Spektrogramme ausgewählter Hörproben (`Tools/analyze.py`) – KEYS mit gespreizten, unterschiedlich schnell
abklingenden Teiltönen, VOX ohne Pumpen bei hohen Tönen, GRAIN ohne Sub-Bass. Standalone startet unter Linux (Xvfb).

## Nicht getestet

- **IDEA in einer echten DAW**: Ziehen der MIDI-Datei in FL Studio (Playlist, Piano Roll) und andere DAWs, das Speichern-Fenster, Hören der Vorschau. Getestet sind Datei, Inhalt und Ablauf ohne Maus.

- **Echtes FL Studio und andere DAWs** (Windows/Mac). Der Windows-Workflow baut, testet, prüft das VST3 von außen und lässt pluginval laufen.
- **macOS** (AU) – Workflow mitgeliefert, von Hand zu starten.
- Mit echtem MIDI-Keyboard / Controller (MIDI Learn ist mit simulierten CC-Nachrichten getestet), hochauflösendem Bildschirm.
- **Klang mit Ohren** – nur gemessen. Die Qualitätsprüfung fängt typische Fehler (Matsch, Pfeifen, Starre, Dumpfheit), ersetzt aber kein Hören. Ob TINE wie ein E-Piano mit Zungen klingt und die neuen Presets wirklich spannend sind, entscheidet das Hören.
  Die Ähnlichkeits-Prüfung misst Unterschiede, nicht Geschmack.
- v3: keine Hörproben mehr (auf Wunsch). `--render` gibt es weiterhin.
