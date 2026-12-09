# IDEA – Bestandsaufnahme und Plan (09.12.2026)

## Was es schon gibt

| Teil | Stand | Entscheidung |
|---|---|---|
| Scale Lock | `Source/music/NoteProcessor` + `Scales.h`: 10 Skalen, Einrasten gespielter Töne | bleibt, wird nicht angefasst |
| Chord-Taste | `NoteProcessor`: ein Ton → Akkord (MINOR, MIN7, MIN9, ADD9, SUS2 …), Strum | bleibt; IDEA hat eigene Akkord-Logik (Stufen, Voicings, Stimmführung) |
| ARP | `Source/music/Arpeggiator` | bleibt |
| Skalen-Tabelle | `Scales.h` (JUCE-frei, echtzeitfest) | IDEA nutzt dieselben Intervalle (eine Quelle für Tonleitern) |
| IDEA-Knopf, Melodie-Erzeugung | gab es in v1 (`Idea.h/.cpp`, nur Melodie, 3 Stile, kein Akkord/Bass, kein Bewertungsfilter); in v2 entfernt, alte Projektdaten werden beim Laden verworfen | **neu gebaut**, zu schwach für die Anforderungen. Übernommen wird nur die bewährte Idee der Übergabe an den Audio-Thread (Seqlock) |
| MIDI-Export, Drag & Drop | nicht vorhanden | neu |

## Was gebaut wird

1. **Musik-Kern** `Source/music/idea/`: reines C++20 ohne JUCE, deterministisch, mit eigenem Zufallsgenerator (keine `std::`-Verteilungen und keine Funktionen wie `exp/log/pow`, die auf Windows und Linux minimal anders rechnen können)
   - **Theory**: Skalen (Natürlich Moll, Harmonisch Moll, Phrygisch, Dorisch, Moll-Pentatonik, Dur)
     - Jede Skala hat eine Harmonie-Skala für die Akkorde. Bei Moll-Pentatonik ist das Natürlich Moll, die Melodie bleibt in der Pentatonik.
     - Akkorde aus Terzschichtung der Stufe; Typen Dreiklang, 7, add9, sus2, ohne Quinte, offene Lage, „dark voicing“
   - **Voicing**: Alle Umkehrungen und Lagen im Register werden aufgezählt, gewählt wird die kleinste Bewegung zum vorigen Akkord.
   - **Progressions**: Stufenfolgen aus den Stil-Profilen, mit Längen 2/4/8 Takte und Wechseln auf Takt oder Halbtakt
   - **Rhythmen**: Akkord-Muster als Zeichenketten im Profil: gehalten, Stabs, Offbeat, Arpeggio auf/Welle/Zufall, Pluck
   - **Melodie**:
     - Motiv (1–2 Takte, 3–7 Töne), dann Abwandlung, Antwort und Schlusswendung
     - Akkordtöne auf betonten Zählzeiten, Sekunden und Terzen, Sprünge werden zurückgeführt
     - Pausen nach Dichte, Synkopen, Triolen-Verzierungen
   - **Bass**: Grundtöne C1–C2 mit Rhythmus aus dem Profil, Slide/Tie-Markierung
   - **Bewertung**: bis zu 30 Kandidaten, Punktwert mit Gewichten aus der Profildatei, der beste gewinnt
   - **Stil-Profile**: `Source/music/idea/idea_profiles.json` (CLOUD, TRAP, DRILL, EMO; Mood Dark/Sad/Hype). Sie werden als Daten eingebettet, eine eigene Datei im Benutzerordner kann sie später überschreiben. Gelesen wird mit einem kleinen eigenen JSON-Leser, damit der Kern JUCE-frei bleibt.
   - **Seed**: Eine Idee entsteht aus Seed und Einstellungen. Für „Nur Akkorde/Melodie/Rhythmus neu“ gibt es Unter-Varianten, damit jede Idee wieder herstellbar bleibt.
2. **Bericht** `NightTests --idea-report`: 2.000 Ideen pro Stil und Skala, Kennzahlen nach `Docs/IDEA_REPORT.md`
3. Danach, nach Rücksprache: Sequencer und Vorschau, Bedienung, MIDI-Export mit Drag & Drop, Oberfläche

## Zeitraster
96 Ticks pro Viertel. Damit gehen 1/16 (24), 1/8 (48) und Triolen (1/16T = 16, 1/8T = 32) ganzzahlig auf.
