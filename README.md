# AYJAX NIGHT

Instrument (VST3 + Standalone, AU optional) für dunkle, melodische Sounds – ohne Samples, alles in Echtzeit erzeugt.
Teil der AYJAX-Reihe (Visuals, Places). Anleitung für Kunden: [BEDIENUNG.md](BEDIENUNG.md). Was getestet ist: [TESTPLAN.md](TESTPLAN.md).

**Stand: v5 (Klangqualität)** – neun Engines (BODY, TINE, KEYS, FORMANT, GRAIN, PAD, AIR, BELL, PLUCK), zwei Sounds A/B mit BLEND – auf der Hauptseite
wählt man pro Sound einen von 50 fertigen Klängen (statt das Instrument umzuschalten),
Pitch-Hüllkurve, LOW CUT und CLICK je Sound, Bass mono unter ~140 Hz, analoge Toleranzen pro Stimme, 16 Stimmen, XY-Feld (MOOD × SPACE) plus GRIT/MOTION, Geräusch-Ebene ATMOS (Vinyl, Regen, Wind,
Tape, Funk), Effektkette Tape → VHS Wobble → Chorus → WARP (Phaser, Auto-Pan, Ring, Kamm, Frequenz-Shift, Stutter) →
Ping-Pong-Delay → Hall mit Shimmer und Reverse, zwei LFOs, Scale Lock, Akkord-Raster mit Strum, Humanize, MIDI Learn,
46 Werkspresets in fünf Gruppen (Keys, Pads, Plucks, Leads, Bass; geschichtet nach Rollen, nach Probehören ausgesiebt, einige aggressiv) mit Browser,
ARP (Arpeggiator im Takt), PUMP (Sidechain-Pumpen im Takt) und VIBRATO (setzt nach dem Anschlag ein), (Suche, eigene Presets, Favoriten, Würfel), Tests, Bildschirmfotos.
v3 hat alle Fast-Duplikate entfernt: ein Test (`--similarity`) stellt sicher, dass kein Preset wie ein anderes klingt –
auch nicht, wenn man an den Hauptreglern ein Stück dreht.
v5 prüft zusätzlich die Klangqualität jedes Presets per Messung (`--quality`): Bass mono, keine stechenden Resonanzen,
Bewegung beim Halten, True Peak, Lagen, Anschlag, Modulationsrad, nicht dumpf. Regeln und Quellen: [Docs/SOUNDDESIGN.md](Docs/SOUNDDESIGN.md).
**IDEA** (Branch `v2-ambient`): Akkord-, Melodie- und Bass-Generator nach Regeln (Stile CLOUD/TRAP/DRILL/EMO, Seeds, Sperren,
Verlauf, Favoriten), Vorschau mit Night-Sounds auf eigenen Stimmen im Host-Takt, MIDI per Drag & Drop. Plan und Entscheidungen:
[Docs/IDEA_NOTES.md](Docs/IDEA_NOTES.md), Bericht über 48.000 Ideen: [Docs/IDEA_REPORT.md](Docs/IDEA_REPORT.md).

## Bauen unter Linux Mint

```bash
# einmalig: Werkzeuge und Bibliotheken
sudo apt install build-essential cmake ninja-build git \
  libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev \
  libxcomposite-dev libfreetype-dev libfontconfig1-dev libgl1-mesa-dev xvfb

cd ~/ayjax-night

# einmalig: JUCE im selben Stand wie AYJAX Visuals und Places (9.0.4) holen - liegt nicht im Repo
git init JUCE
git -C JUCE fetch --depth 1 https://github.com/juce-framework/JUCE.git 454fe891acc8204f99f4ef1e3a28c84b1a4da145
git -C JUCE checkout FETCH_HEAD

# bauen
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build

# testen (Rückgabewert 0 = alles grün)
./build/NightTests                                   # alle Tests inkl. Rechenzeit (~1 min)
./build/NightTests --verbose                         # mit allen Messwerten
./build/NightTests --only-render --render Hoerproben # Hörproben aller Presets + Makro-Spannen (optional, viele GB)
./build/NightTests --similarity /tmp/sim.txt     # nur die Ähnlichkeits-Prüfung (~3 min), Bericht + Abstands-Tabelle (.csv)
./build/NightTests --source-similarity /tmp/s.txt # dasselbe für die Klänge (Sound A/B)
./build/NightTests --source-levels               # Lautheit jedes Klangs allein
./build/NightTests --quality [/tmp/q.txt]       # Klangqualität aller Presets als Tabelle (Regeln: Docs/SOUNDDESIGN.md)
./build/NightTests --engine-demo EngineDemos            # rohe Beispiele der neuen Engines und der ATMOS-Arten
xvfb-run -a ./build/NightTests --shots Docs/Screenshots
xvfb-run -a ./build/NightHostCheck_artefacts/Release/NightHostCheck "build/AyjaxNight_artefacts/Release/VST3/AYJAX NIGHT.vst3"
                                                     # das fertige VST3 wie eine DAW laden und prüfen

# starten
"./build/AyjaxNight_artefacts/Release/Standalone/AYJAX NIGHT"

# VST3 für Linux-DAWs installieren
mkdir -p ~/.vst3 && cp -r "build/AyjaxNight_artefacts/Release/VST3/AYJAX NIGHT.vst3" ~/.vst3/
```

Windows baut GitHub Actions (`.github/workflows/build-windows.yml`): VST3, Standalone, Tests (ohne Rechenzeit-Messung,
die schwankt auf geteilten Servern), Host-Prüfung des fertigen VST3 und pluginval bei jedem Push auf `main`.
macOS ist vorbereitet (`build-macos.yml`, von Hand starten): Universal Binary mit VST3, AU und Standalone, unsigniert.

## Aufbau

```
Source/Params.*            alle Parameter in EINER Tabelle (ID, Name, Bereich, Standard, Einheit, Tooltip)
Source/Macros.*            MOOD/SPACE/GRIT/MOTION: Tabelle "Makro -> Parameter, Weite, Kurve", Übergabe an den Audio-Thread ohne Sperren
Source/Synth.*             Audio-Thread: 16 Stimmen x 2 Layer, MIDI (probengenau), Glättung, LFOs,
                           Tape -> Wobble -> Chorus -> WARP -> Delay -> Hall (+Shimmer, Reverse) -> Breite (Bass mono) -> OUT -> Begrenzer
Source/PluginProcessor.*   Parameter, Zustand (Version 9 + Übernahme alter Zustände), MIDI Learn, Makros, Presets
                           (mit kurzem Aus-/Einblenden), IDEA-Vorschau (drei eigene Synths)
Source/PluginEditor.*      Oberfläche
Source/engines/            Engine.h (Schnittstelle), BellEngine (FM), PluckEngine (Karplus-Strong),
                           PadEngine (Morph + Unison), AirEngine (Formant-Chor mit Atem),
                           KeysEngine (Klavier, modal: gespreizte Teiltöne, zwei Saiten, Hammer, Dämpfer),
                           VoxEngine (Vocal Chops: Formant-Stimme mit Silben), GrainEngine (Körner-Texturen),
                           TineEngine (E-Piano: Zunge + Klangstab, nichtlinearer Tonabnehmer),
                           BodyEngine (NYLON, CELLO, REED, HORN: bis 64 Teiltöne durch einen Korpus mit Resonanzen), EngineRegistry
Source/dsp/                Hüllkurve, Sinus-Tabelle, WaveBank (bandbegrenzte Säge/Puls), Tape (4x Oversampling),
                           Effects.h (Wobble, Chorus, Ping-Pong, Oktave hoch, Reverse, LFO), Atmos.h (Geräusch-Ebene),
                           Warp.h (Phaser, Auto-Pan, Ring, Kamm, Frequenz-Shift, Stutter),
                           Hall (FDN), Filter
Source/music/              Scales.h (Skalen, Akkorde), NoteProcessor (Scale Lock, Akkorde, Strum, Humanize)
Source/music/idea/         IDEA-Musik-Kern ohne JUCE: Theorie, Voicings, Generator, Bewertung, Stil-Profile (idea_profiles.json)
Source/idea/               IDEA im Plugin: Sequencer (Audio-Thread, lock-frei), Sitzung (Verlauf, Zustand), MIDI-Export, Oberfläche
Source/presets/            PresetLibrary (Werk + eigene Presets, Favoriten) + factory/*.json (Werkspresets als Daten),
                           SourceLibrary + sources/*.json (Klänge für Sound A/B: fertige Layer ohne Effekte)
Source/ui/                 Regler, Auswahlfelder, Tastatur, Hintergrund, PresetBrowser,
                           Controls (XY-Feld, Schieber, Engine-Karte mit erklärendem Bild);
                           ui/shared = gemeinsame AYJAX-Optik (wie Visuals/Places)
Tests/                     Test-Programm ohne Oberfläche; HostCheck/ = lädt das fertige VST3 wie eine DAW
Tools/make_presets.py      erzeugt die älteren Werkspresets (ohne die in removed_presets.txt)
Tools/make_presets_v4.py   erzeugt die Ausgangswerte der v4-Werkspresets
Tools/make_presets_v5.py   erzeugt die Ausgangswerte der neuen, geschichteten Presets (v5, v5b, v6) samt ihrer Klänge und Makro-Abweichungen
Tools/edit_preset.py       ändert ein Werkspreset und zieht den passenden Klang (Sound A/B) mit
Tools/fit_reference.py     passt die Klangfarbe an Referenz-Fingerabdrücke an (reference_prints.json, ohne Audio)
Tools/select_distinct.py   wählt aus dem Ähnlichkeits-Bericht eine Menge klar verschiedener Presets oder Klänge
Tools/make_sources.py      leitet Klang-Kandidaten aus den Layern der Werkspresets ab
Tools/level_sources.py     gleicht die Pegel der Klänge auf -20 LUFS ab
Tools/level_presets.py     gleicht die Preset-Pegel auf -20 LUFS ab
Tools/analyze.py           Hörproben als Spektrogramm/Kennzahlen prüfen
```

### Neue Engine hinzufügen
1. `Source/engines/NeueEngine.h/.cpp` – erbt von `Engine` (prepare, reset, start, render, silent).
2. In `Engine.h` den Typ **hinten** an `EngineType` hängen, in `EngineRegistry.cpp` eintragen.
3. In `Params.cpp` den Namen **hinten** an `engineNames()` hängen, eigene Regler hinten an die Parametertabelle.

### Neues Preset
Ablauf und Regeln: [Docs/SOUNDDESIGN.md](Docs/SOUNDDESIGN.md). Kurz: Eintrag in `Tools/make_presets_v5.py`
(schreibt Preset und Klänge), Pegel abgleichen, dann müssen `--quality`, `--similarity` und `--source-similarity` grün sein.
Fehlende Parameter = Standard. Jeder Layer jedes Werkspresets muss als Klang in `sources/` stehen (Test).

```bash
python3 Tools/make_presets_v5.py --only "Name"  # nur das neue/geänderte Preset (setzt seine Pegel zurück)
cmake --build build --target NightTests
./build/NightTests --levels > /tmp/levels.txt   # Lautheit jedes Presets (Melodie mit Bass; Pads/Air/Textures: Akkorde; Leads/Mono: einstimmig)
python3 Tools/level_presets.py /tmp/levels.txt  # a_level / b_level auf -20 LUFS; neu bauen und wiederholen, bis 0 angepasst
```

Ein Preset ändert nie die Spielhilfen (SCALE, KEY, CHORD, STRUM, HUMAN) und nie das Tempo –
die gehören zum Song, nicht zum Klang (`params::isSoundParam`).
