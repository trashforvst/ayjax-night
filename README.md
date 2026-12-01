# AYJAX NIGHT

Instrument (VST3 + Standalone, AU optional) für dunkle, melodische Sounds – ohne Samples, alles in Echtzeit erzeugt.
Teil der AYJAX-Reihe (Visuals, Places). Anleitung für Kunden: [BEDIENUNG.md](BEDIENUNG.md). Was getestet ist: [TESTPLAN.md](TESTPLAN.md).

**Stand: v2 (Ambient Trap)** – sieben Engines (KEYS, VOX, GRAIN, PAD, AIR, BELL, PLUCK), zwei Sounds A/B mit BLEND,
16 Stimmen, XY-Feld (MOOD × SPACE) plus GRIT/MOTION, Geräusch-Ebene ATMOS (Vinyl, Regen, Wind, Tape, Funk),
Effektkette Tape → VHS Wobble → Chorus → Ping-Pong-Delay → Hall mit Shimmer und Reverse, zwei LFOs, Scale Lock,
Akkord-Raster mit Strum, Humanize, MIDI Learn, 136 Werkspresets mit Browser (Suche, eigene Presets, Favoriten, Würfel),
Tests, Hörproben, Bildschirmfotos. IDEA (Melodie-Generator) gibt es seit v2 nicht mehr.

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
./build/NightTests --only-render --render Hoerproben # Hörproben aller 136 Presets + Makro-Spannen (1224 WAV, ~6 min, ~4.5 GB)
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
                           Tape -> Wobble -> Chorus -> Delay -> Hall (+Shimmer, Reverse) -> Breite -> OUT -> Begrenzer
Source/PluginProcessor.*   Parameter, Zustand (Version 4 + Übernahme alter Zustände), MIDI Learn, Makros, Presets
                           (mit kurzem Aus-/Einblenden)
Source/PluginEditor.*      Oberfläche
Source/engines/            Engine.h (Schnittstelle), BellEngine (FM), PluckEngine (Karplus-Strong),
                           PadEngine (Morph + Unison), AirEngine (Formant-Chor mit Atem),
                           KeysEngine (Klavier, modal: gespreizte Teiltöne, zwei Saiten, Hammer, Dämpfer),
                           VoxEngine (Vocal Chops: Formant-Stimme mit Silben), GrainEngine (Körner-Texturen), EngineRegistry
Source/dsp/                Hüllkurve, Sinus-Tabelle, WaveBank (bandbegrenzte Säge/Puls), Tape (4x Oversampling),
                           Effects.h (Wobble, Chorus, Ping-Pong, Oktave hoch, Reverse, LFO), Atmos.h (Geräusch-Ebene),
                           Hall (FDN), Filter
Source/music/              Scales.h (Skalen, Akkorde), NoteProcessor (Scale Lock, Akkorde, Strum, Humanize)
Source/presets/            PresetLibrary (Werk + eigene Presets, Favoriten) + factory/*.json (Werkspresets als Daten)
Source/ui/                 Regler, Auswahlfelder, Tastatur, Hintergrund, PresetBrowser,
                           Controls (XY-Feld, Schieber, Engine-Karte mit erklärendem Bild);
                           ui/shared = gemeinsame AYJAX-Optik (wie Visuals/Places)
Tests/                     Test-Programm ohne Oberfläche; HostCheck/ = lädt das fertige VST3 wie eine DAW
Tools/make_presets.py      erzeugt die Werkspresets 13-136 (die 12 aus Schritt 1 bleiben von Hand)
Tools/level_presets.py     gleicht die Preset-Pegel auf -20 LUFS ab
Tools/analyze.py           Hörproben als Spektrogramm/Kennzahlen prüfen
```

### Neue Engine hinzufügen
1. `Source/engines/NeueEngine.h/.cpp` – erbt von `Engine` (prepare, reset, start, render, silent).
2. In `Engine.h` den Typ **hinten** an `EngineType` hängen, in `EngineRegistry.cpp` eintragen.
3. In `Params.cpp` den Namen **hinten** an `engineNames()` hängen, eigene Regler hinten an die Parametertabelle.

### Neues Preset
Eine JSON-Datei in `Source/presets/factory/` (Format steht in `PresetLibrary.h`) oder ein Eintrag in
`Tools/make_presets.py`. Fehlende Parameter = Standard. Danach die Pegel abgleichen:

```bash
python3 Tools/make_presets.py                   # nur nötig, wenn das Skript geändert wurde (Pegel bleiben erhalten)
cmake --build build --target NightTests
./build/NightTests --levels > /tmp/levels.txt   # Lautheit jedes Presets (Melodie mit Bass; Pads/Air/Textures: Akkorde; Leads/Mono: einstimmig)
python3 Tools/level_presets.py /tmp/levels.txt  # a_level / b_level auf -20 LUFS; neu bauen und wiederholen, bis 0 angepasst
```

Ein Preset ändert nie die Spielhilfen (SCALE, KEY, CHORD, STRUM, HUMAN) und nie das Tempo –
die gehören zum Song, nicht zum Klang (`params::isSoundParam`).
