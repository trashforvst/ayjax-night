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
3. Sequencer und Vorschau, Bedienung, MIDI-Export mit Drag & Drop, Oberfläche (`Source/idea/`, gebaut am 10.12.2026)

## Zeitraster
96 Ticks pro Viertel. Damit gehen 1/16 (24), 1/8 (48) und Triolen (1/16T = 16, 1/8T = 32) ganzzahlig auf.

## Entscheidungen beim Bau (Stand Bericht)

- **Mood und Skalenwahl**: Mood ändert die vom Nutzer gewählte Skala nicht heimlich. „Skalenwahl“ heißt: Bei Hype (60 %) und Sad (10 %) wird die Stufe v in Moll zum Dur-Akkord mit Leitton (harmonisch Moll). Die Melodie nimmt über diesem Akkord den Leitton statt der kleinen Septime, damit nichts reibt. Mood steuert außerdem Akkordtypen, Dichte und Register (Dark etwas tiefer, Hype etwas höher und dichter).
- **Verminderte und übermäßige Dreiklänge** werden in Folgen übersprungen. Beispiel: DRILL i–bII–i–VII gibt es nur in Phrygisch, wo bII ein Dur-Akkord ist.
- **Offene und dunkle Lage** brauchen den Grundton unten. Springt dadurch alles parallel (mehr als 4 Halbtöne je Stimme), nimmt der Generator für diesen Akkord die enge Lage derselben Töne.
- **Pentatonik**: Akkorde aus natürlich Moll, Melodie rein pentatonisch. Das Einrasten auf Akkordtöne achtet auf die Sprunggrenze, weil pentatonische Stufen größer sind.
- **Rhythmus vor Tonhöhen**: Der Melodie-Rhythmus steht fest (Rhythmus-Seed). Die 30 Kandidaten unterscheiden sich nur in den Tönen. So ändert „Nur Melodie neu“ wirklich nur die Töne.
- **Determinismus**: Sechs feste Ideen haben einen festen Fingerabdruck im Test. Die Windows-CI prüft ihn mit. Wenn sich Regeln ändern, ändern sich die Fingerabdrücke; der Test zeigt dann die neuen Werte zum Eintragen.
- **Gleitkomma**: Der Generator rechnet nur mit ganzen Zahlen. So kommen auf jedem System die gleichen Noten heraus.

## Entscheidungen beim Bau (Schritte 3–7, 10.12.2026)

Dateien: `Source/idea/IdeaSequencer.*` (Audio-Thread), `IdeaSession.*` (Zustand, Message-Thread), `IdeaMidi.*` (Export), `IdeaPanel.*` (Oberfläche).

- **Wer erzeugt wo**: Eine Idee braucht etwa 0,1 ms. Sie wird im Message-Thread erzeugt (nie im Audio-Thread). Der Audio-Thread bekommt nur eine fertige Tonliste über einen lock-freien Dreifach-Puffer (ein Schreiber, ein Leser, keiner wartet). Die Klänge der Vorschau kommen über einen zweiten Dreifach-Puffer.
- **Vorschau auf eigenen Stimmen**: Drei eigene Night-Synths (Akkorde, Melodie, Bass) mit Werks-Presets oder dem eingestellten Klang („THIS PATCH“). So stoßen Vorschau und Host-Noten nie zusammen, und der Klang des Hauptsounds ändert sich nicht. Die Vorschau-Synths rechnen nur, solange etwas spielt (plus 4 s Ausklang). Für die Vorschau ist die Geräusch-Ebene (ATMOS) aus. Der Bass läuft einstimmig mit Legato, damit die Slides gleiten.
- **Probengenau ohne Doppel**: Ein Ereignis auf Tick T klingt ab der ersten Probe mit Stelle ≥ T. Jeder Block nimmt genau die Ticks im Fenster (a − 1 Probe, a + (n−1) Proben]. So teilen sich die Blöcke die Zeit lückenlos, und die Ereignisse sind bei jeder Blockgröße gleich (Test mit 512 gegen 37/1000/64/333/4096/1/129 Proben).
- **Host**: Spielt der Host, folgt die Vorschau der Songposition (Takt 1 = Anfang der Idee). Bei einem Sprung von mehr als 2 Ticks (Loop des Hosts, Klick in die Zeitleiste) gehen alle Töne aus, und was an der neuen Stelle klingen müsste, wird nachgeholt. Hält der Host an, hält die Vorschau mit an. Steht der Host, läuft die Vorschau frei im Tempo des Hosts (Standalone: BPM-Feld).
- **Keine hängenden Töne**: Jeder gestartete Ton steht in einer Liste mit seinem Ende. Stopp, Sprung, neues Muster und Loop-Ende beenden ihn sicher. Gleiche Taste noch an: erst aus, dann an.
- **Slides**: Ein Bass-Ton mit Slide überlappt den nächsten um höchstens 6 Ticks (1/16 Triole = 16). Ein Mono-808 mit Legato gleitet dann. Im MIDI-Export genauso.
- **Sperren** gelten für NEW IDEA. Die Tasten „nur … neu“ ändern ihren Bereich auch, wenn er gesperrt ist (die Taste ist der ausdrückliche Wunsch).
- **Verlauf**: Neue Ideen kommen ans Ende (nichts wird überschrieben). Über 30 fällt die älteste Idee heraus, die kein Favorit ist. Eine Einstellung an einem Favoriten zu ändern legt eine neue Idee an; der Favorit bleibt, wie er war.
- **Humanize**: höchstens ±3 Ticks (etwa ±13 ms bei 140 BPM) und ±9 Anschlag, aus dem Seed – also bei jedem Abspielen und Export gleich. Gleicher Einsatz = gleiche Verschiebung (Akkorde bleiben zusammen).
- **Zustand**: Unterknoten `IDEAGEN` (Zustandsversion 8). Der alte Knoten `IDEA` (Version 3) wird weiter verworfen. Projekte ohne `IDEAGEN` laden normal; die Idee bleibt dann, wie sie ist.
- **MIDI**: Format 1, 96 Ticks je Viertel, Spur 0 mit Name, Tempo und 4/4, dann Chords, Melody, Bass (Kanal 1). Drag-Dateien liegen in `Dokumente/AYJAX/Night/Idea MIDI` und werden nach 48 Stunden oder ab 40 Dateien aufgeräumt (der DAW liest die Datei beim Ablegen).
- **Nicht gebaut**: MIDI-Ausgang des Plugins (würde die Plugin-Art im Host ändern) und MIDI über die Zwischenablage (das Betriebssystem kennt dafür kein allgemeines Format). Die Zwischenablage nimmt den Seed.
