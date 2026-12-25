# Sounddesign-Wissen für AYJAX NIGHT

Dieses Dokument ist das Gedächtnis für jede künftige Arbeit an Klängen. Es fasst zusammen, was professionelle Sounddesigner über gute Synth-Klänge sagen (Quellen unten). Es beschreibt auch, wie diese Regeln in AYJAX NIGHT umgesetzt und automatisch geprüft werden.

Grundsatz: Niemand hört hier mit. Darum wird jede Regel als Messung formuliert und in `Tests/QualityTests.cpp` geprüft. Für jede Messung gibt es eine Gegenprobe, die zeigt, dass die Messung wirklich unterscheidet.

---

## 0. Was beim Probehören ankam (05.12.2026) – wichtiger als jede Messung

| gut / nice | okay | weg |
|---|---|---|
| Night Organ, Soft Lead, Moonlit Pad, Slow Dusk, Lucid Choir, Velvet Strings | Muffled Grand, Felt Night, Warm Choir, Particle Haze, Trance Arp, Vowel Lead, Silk Sub, Night 808; Trance Saws „mid“ | Psych Tines, Warm Tines, Crystal Keys, Night-Glocken (Soft Bell, Glass Mallet), Dark Pluck, Emo Pluck, Breath Flute |

**Richtung daraus:**
- Weiche, gehaltene, warme Klänge kommen an: Orgel, dunkle Flächen, Chöre, ein dunkler Säge-Lead.
- Perkussiv-helle Klänge fallen durch: FM-Glocken, gezupfte Saiten (Karplus), E-Piano-Zungen, Glas-Klavier, Atem-Lead.
- Rauschen stört (Lucid Choir: Atem und Shimmer reduziert).
- Ein hörbares Wabern im Lead nervt (Astral Lead: Vibrato raus). Bewegung lieber versteckt (Drift, Chorus, Hall) statt als deutliches LFO-Zittern.
- Gewünscht: mehr hochwertige Sounds, auch aggressivere. Dafür kamen dazu: Rage Lead, Reese Bass, Hard 808, Rust Pad, Square Stab, Dirty Organ.

---

## 1. Die Regeln

### Klang im Instrument bauen, Effekte nur zum Veredeln
Effekte sollen einen Klang verbessern, nicht erschaffen. Die eigentliche Arbeit passiert in Oszillator, Filter und Hüllkurve. Dann bleibt der Mix leichter, und der Klang hält auch trocken.
- Umsetzung: Die Klänge für Sound A/B werden **trocken** verglichen (`--source-similarity`). Ein Klang muss ohne Hall und Chorus eigenständig sein.

### Schichten mit Rollen statt einem Oszillator
Große Klänge entstehen aus mehreren Schichten, und jede hat eine Aufgabe:
- **Körper/Sub**: tief, mono, ohne Effekte
- **Mitte/Charakter**: die Klangfarbe
- **Luft/Glanz**: nur Höhen

Klassisch ist ein Bass aus einer verzerrten Mitten-Schicht und einem tiefen Sub. Ebenso beliebt: ein erkennbarer Klang (Klavier) mit einem abstrakten (Glocke, Atem) darüber.
- Umsetzung: Layer A und B mit **LOW CUT** pro Layer (12 dB/Okt.). Die obere Schicht bekommt die Tiefen weggeschnitten, dann wird es nicht matschig.
- Faustregel für LOW CUT: unter dem tiefsten Grundton bleiben, den die Schicht im üblichen Spielbereich erzeugt. Eine Glocke eine Oktave höher braucht ca. 350 Hz, nicht 700 Hz. Sonst fehlen die Grundtöne, und die Schicht verschwindet (so in diesem Durchgang passiert und gemessen).
- Vorsicht bei Pegeln: Die Engines sind unterschiedlich laut (BELL ist deutlich leiser als KEYS). Jede Schicht deshalb einzeln anhören bzw. messen (`--render-json` mit `a_on=false`).

### Bass mono
Unter ca. 150 Hz gehört der Bass in die Mitte. Clubanlagen sind oft mono, und das Ohr ortet tiefe Töne kaum. Mastering-Ingenieure fassen den Bass unter 150 Hz ohnehin mono zusammen.
- Umsetzung: In der Ausgangsstufe wird das Seitensignal unter ~140 Hz mit 24 dB/Okt. entfernt (immer an).
- Prüfung: Unter 110 Hz liegt das Seitensignal mindestens 18 dB unter der Mitte.

### Kein Hall und kein Delay auf Bässen
Hall und Delay machen Bässe matschig.
- Umsetzung: Die Bass-Presets haben HALL aus und WIDTH 0. Der Hall-Eingang hat sowieso einen Hochpass (12 dB/Okt. ab ~140 Hz).

### Hochpass gegen Matsch, Tiefpass gegen Härte, Sättigung für Obertöne
- Ein Tiefpass glättet harte Höhen.
- Ein Hochpass verhindert Matsch.
- Sättigung fügt Obertöne hinzu, damit dünne Klänge dicker werden und auch auf kleinen Boxen hörbar sind.
- „Bandbreite begrenzen“ mit steilen Hoch- und Tiefpässen macht digitale Klänge wärmer.
- Umsetzung: LOW CUT und CUTOFF pro Layer, GRIT/Tape mit 4-fachem Oversampling. Der 808 bekommt deutlich Bandsättigung, damit er auf Handy-Lautsprechern zu hören ist.

### Keine stechenden Resonanzen
Schmale Spitzen zwischen 1.5 und 8 kHz klingen billig, nasal oder pfeifend.
- Prüfung: Der Akkord wird in sechs Lagen (Ganztonschritte) gespielt und die Spektren werden gemittelt. Obertöne wandern mit, feste Resonanzen bleiben stehen. Kein 1/12-Oktav-Band darf mehr als 7.5 dB über der umliegenden Oktave liegen.
- Gegenprobe: Filter-Resonanz 92 % bei 3 kHz misst knapp 8 dB und fällt durch.
- Gefunden und behoben: Der dritte Formant der AIR-Engine war zu schmal (Q 11) und pfiff bei ~2.7 kHz. Jetzt Q 6 und leiser.

### Bewegung, aber nicht taktgebunden
Statische Klänge wirken maschinenhaft. Bewegung entsteht durch LFOs auf Tonhöhe, Filter und Panorama, durch leichte Verstimmung wie bei analogen Synths und durch Chorus/Unison. Freie (nicht taktgebundene) Raten wirken organischer.
- Umsetzung:
  - **Analoge Toleranzen**: Jede der 16 Stimmen hat minimal andere Filter-Lage (±0.05 Okt.) und Hüllkurvenzeiten (±4 %), wie die Bauteile einer echten Polyphonie. Die Tonhöhen-Toleranz (±1.2 Cent) gibt es nur mit DRIFT PITCH, damit die Stimmung präzise bleibt, wenn man sie braucht.
  - HUMANIZE streut zusätzlich pro Ton das Filter.
  - Neue Presets nutzen freie LFO-Raten (z. B. 0.12 Hz Filter, 4.2–5.6 Hz Tremolo/Rotor).
- Prüfung (Flächen und Leads): Ein gehaltener Ton (kein Akkord, weil Akkorde immer schweben) wird 5.5 s lang beobachtet. Die Bandpegel müssen nach Abzug des Verlaufs mindestens 0.4 dB streuen.
- Gegenprobe: Eine starre Säge misst 0.12 dB, dieselbe mit Chorus und Drift 1.0 dB.

### Ein kurzer Klick am Anfang
Ein kurzes Geräusch am Anfang eines Klangs (Stockklick, Rauschstoß) gibt ihm einen definierten Anschlag. Bei Orgeln ist es der Tastenklick, bei Flöten das Anblasgeräusch.
- Umsetzung: **CLICK** pro Layer. Das ist ein Rauschband von ca. 1.5–7 kHz, das in ca. 3 ms abklingt und bei hartem Anschlag lauter ist.

### Ausdruck: Anschlag und Modulationsrad
- Anschlag kann jeden Parameter steuern, nicht nur die Lautstärke.
- Das Modulationsrad soll immer belegt sein.
- Prüfung:
  - Fest gegen leise angeschlagen gibt mindestens 2 dB mehr Pegel oder mindestens 2 dB mehr Höhen.
  - Das Modulationsrad ganz auf (Rad → MOOD) gibt mindestens 2 dB mehr Höhen oder mindestens 1.5 dB Pegeländerung.
- Lehre: Der Schwerpunkt (Centroid) taugt nicht als Helligkeitsmaß. Bei weichen Klängen sitzt er immer auf dem Grundton. Gemessen wird deshalb der Energieanteil über 1 kHz.
- Lehre: Wenn eine Engine schon an ihrer hellsten Stelle steht oder das Filter offen ist, kann MOOD nichts mehr tun. Dann das Filter tiefer setzen, damit MOOD Platz hat. Oder eine Schicht dazunehmen, deren Helligkeit MOOD steuert (BELL-Brightness).

### Über die ganze Tastatur testen
Jeder Klang muss tief, mittel und hoch funktionieren, leise und fest angeschlagen und mit dem Modulationsrad.
- Prüfung: Die Töne 36 / 60 / 84 müssen alle hörbar sein und dürfen höchstens 15 dB auseinanderliegen.
- Gefunden: „Muffled Grand“ war oben 20 dB leiser, weil KEY TRACK fast 0 war. Jetzt 40 %.

### Nicht dumpf
- Prüfung: Im Akkord muss der Anteil über 1 kHz größer als −48 dB sein. Sonst klingt es wie durch eine Decke.

### Mono-tauglich bleiben
Breiten-Tricks (Unison-Spreizung, Haas-Verzögerung, gegenphasige Schichten) klingen in Stereo groß, löschen sich aber in Mono aus. Mono-Wiedergabe gibt es auf Handys, Smart-Speakern und in Clubs.
- Prüfung: Der Akkord wird zu (L+R)/2 summiert und gegen den mittleren Pegel der Seiten verglichen. Gleich ergibt 0 dB, unkorreliert −3 dB, gegenphasig deutlich weniger. Grenze: −4 dB.
- Stand: Alle Presets liegen zwischen 0 und −1.1 dB. AYJAX hat keine Haas-Tricks, und die Breite kommt aus Chorus, Drift und Hall.

### Auf dem Handy hörbar
Ein 808 oder Sub, der im Studio groß klingt, verschwindet auf Handy- und Laptop-Lautsprechern. Er braucht Obertöne darüber: Sättigung, eine Dreieck- oder Sägen-Schicht.
- Prüfung: Der Klang geht durch einen Hochpass bei 300 Hz mit 24 dB/Okt., als Modell eines kleinen Lautsprechers. Was übrig bleibt, darf höchstens 20 dB unter dem vollen Pegel liegen. Bässe spielen dafür eine Basslinie (A1–G2), Leads eine Melodie, alle anderen einen Akkord.
- Gefunden und behoben:
  - Night 808 lag bei −33 dB. Die Obertöne-Schicht liegt jetzt eine Oktave höher und ist lauter, das Band-Tiefpassfilter ist fast offen (TAPE TONE dunkelt sonst die Obertöne ab). Ergebnis: ca. −16 dB.
  - Silk Sub: Mitten-Schicht lauter.
- Lehre: Eine Obertöne-Schicht muss mit ihrem Grundton über ~300 Hz liegen oder sehr obertonreich sein. Sonst schneidet der Handy-Lautsprecher sie mit weg. LOW CUT unter dem eigenen Grundton macht die Schicht dagegen fast stumm.

### E-Piano (Zungen)
- Zum Suitcase-Klang gehört ein Stereo-Tremolo (Seiten gegenphasig, also AUTOPAN). Ein Mono-Tremolo mit fest 5.5 Hz gehört eher zu Zungen-Pianos der anderen Bauart.
  - Umsetzung: Warm Tines nutzt jetzt WARP AUTOPAN (frei, 4.6 Hz) statt Lautstärke-LFO.
- Der Hammer macht beim Anschlag ein Geräusch. Auch die „Glocke“ der Zunge (unharmonischer Hochanteil) gehört dazu, ebenso das Dämpfer-Geräusch.
  - Umsetzung: CLICK leise (Warm Tines 10, Psych Tines 4). Der Glocken-Anteil kommt aus TINE TONE.
- Anschlag soll die Klangfarbe steuern, nicht nur die Lautstärke. Die TINE-Engine macht das schon: fest angeschlagen gibt es über 30 dB mehr Höhen.

### 808
- Grundlage: Sinus mit kurzem Tonhöhen-Sturz am Anfang (der „Knock“) und langem Ausklingen. Das Gewicht steckt im Ausklingen.
- Sättigung bringt die Obertöne für kleine Lautsprecher.
- Eine Dreieck-Schicht macht den Klang heller, ohne den Sub zu verlieren.
- Aufteilen in Sub (nur tief) und Mitten mit Verzerrung.
- Umsetzung: Night 808 = Sinus-Sub (A, PITCH +7 st / 70 ms) + obertonreiche Schicht eine Oktave höher (B). Starke Bandsättigung, kein Hall, mono.

### CLICK richtig dosieren
- Gemessen wird die Energie über 2 kHz in den ersten 8 ms gegen den Körper des Tons:
  - Orgel 40: Tastenklick klar hörbar (+11 dB gegenüber ohne)
  - E-Piano 4–10: dezent
  - Flöte 6: Anblasgeräusch
- Ein dunkler Klang verträgt viel weniger CLICK als ein heller, weil der Klick sonst heraussticht.

### Aggressive Sounds
- Verzerrte Leads: Den Tiefpass erst schließen und dann verzerren, das gibt eine warme Kante. Resonanz schärft. Eine Puls-Unteroktave bringt kehliges Brummen.
- Verzerrung verträgt sich schlecht mit starker Unison-Schwebung, es wabert unschön. Rage Lead hat deshalb eine einzelne Säge ohne Unison.
- Reese-Bass: zwei verstimmte Sägen, Tiefpass um 650 Hz ohne Key Track, langsamer freier LFO auf dem Filter (ohne ihn klingt er tot), Verzerrung, Sinus-Sub darunter.
- Harter 808: kürzer, tieferer Tonhöhen-Sturz, mehr Säge im Sinus, sehr starke Bandsättigung.
- Lehre: Zwei ähnliche Bauarten (zwei Sinus-808, zwei Puls-Orgeln, drei Sägen) kollidieren sofort in der Ähnlichkeitsprüfung. Jeder neue Sound braucht eine eigene Grundform:
  - Hard 808: mehr Säge, kürzer, ohne zweite Schicht
  - Dirty Organ: weiche Säge mit Unison statt Puls
  - Dark Brass: gestrichen, weil zu nah an Trance Saws

### MOOD bei Säge/Puls-Sounds
- MOOD schiebt SHAPE etwas nach rechts. Unter der Mitte (Sinus → Säge) wird es dadurch heller, über der Mitte (Säge → hohler Puls) dunkler.
- Für Sounds mit SHAPE ≥ 50 setzt das Preset deshalb eine eigene MOOD-Belegung (`"macros"` im Preset): SHAPE bleibt, das Filter öffnet weiter.
- Das Modulationsrad zählt auch, wenn es die Klangfarbe deutlich verschiebt (≥ 3 dB mittlere Änderung der Terzbänder), etwa bei einem Resonanz-Sweep. Der Anteil über 1 kHz bleibt dabei oft gleich.
- Vorsicht: Eine größere MOOD-Tiefe öffnet nicht nur weiter, sie schließt auch weiter. Bei MOOD 0 darf das Preset nicht verstummen (Test „alle Presets klingen bei Makros 0 % und 100 %“).

### Akustische Instrumente ohne Samples (BODY, 25.12.2026)
- Der Korpus steht fest, die Teiltöne wandern beim Vibrato darüber und werden einzeln lauter und leiser. Das unterscheidet ein Instrument von einer Säge mit LFO.
- Korpus-Resonanzen stauchen: Roh gerechnet verschluckt ein Tal einzelne Grundtöne (gemessen bis 18 dB). Mit Stauchung um den geglätteten Verlauf bleiben Nachbartöne unter 3 dB Sprung. Immer chromatisch messen.
- Zwei gleiche Spieler im Einklang löschen sich aus, wenn sie mit zufälligen Phasen starten (Einbrüche bis −47 dB). Lösung: gemeinsamer Einsatz (gleiche Startphasen) und jeder Spieler ein paar Cent anders.
- Bogen- und Atemgeräusch sehr leise halten (Rauschen stört beim Probehören).
- Zweiter Layer desselben Instruments = derselbe Klang, kein Fast-Duplikat. Die Zufallsfolge je Instanz macht den zweiten Spieler.
- `Tools/level_sources.py` nur mit den Zeilen der neuen Klänge füttern. Sonst verschiebt es auch alte Klänge.

### Pegel und Spitzen
- Alle Presets werden auf −20 LUFS abgeglichen (±0.5), Klänge auf ±0.3. Das hält einen Vergleich fair, denn lauter wirkt sonst „besser“.
- Als Industrie-Richtwerte gelten etwa Bass/Lead zwischen −1 und 0 dB und Flächen bei −6 dB. AYJAX gleicht stattdessen nach Lautheit ab.
- Prüfung: True Peak (4-fach überabgetastet) bei vollem Anschlag und vollem Akkord unter 0 dBFS. Kein Gleichanteil.
- Der Ausgangsbegrenzer begrenzt weich auf höchstens 0.94 (−0.5 dBFS) statt 0.99. So bleibt Reserve für Zwischenwerte, die erst beim Wandeln entstehen. Glass Mallet lag vorher bei +0.1 dBTP.

### Namen
- Nur englische Namen, keine Firmen-, Künstler- oder Songnamen. Der Test hat eine Verbotsliste.

### Sich nicht ähneln
- Jedes Preset ist auch nach Drehen an XY-Feld, GRIT, MOTION, BLEND und den Karten-Reglern noch eigenständig (`--similarity`, Grenzen 10 / 8).
- Für die Klänge gilt dasselbe trocken (`--source-similarity`, 8 / 6.5).
- Lehre: Einen vorhandenen Klang als Schicht wiederzuverwenden, hält die Klang-Liste klein. Das Preset kann dadurch aber einem anderen zu ähnlich werden („Crystal Keys“ mit dem Felt-Night-Klavier war es).

---

## 2. Ablauf für einen neuen Klang

1. **Idee mit Rollen**: Was ist Körper, was Charakter, was Luft? Welche Engine trägt was?
2. **Startwerte** in `Tools/make_presets_v5.py` eintragen und `python3 Tools/make_presets_v5.py --only "Name"` ausführen. Das schreibt das Preset und seine Klänge.
3. Bauen: `cmake --build build`
4. **Pegel**: `./build/NightTests --levels > /tmp/l.txt && python3 Tools/level_presets.py /tmp/l.txt`. Wiederholen, bis „0 presets adjusted“ erscheint.
5. **Qualität**: `./build/NightTests --quality`. Die Tabelle zeigt jede Messung.
6. **Ähnlichkeit**: `./build/NightTests --similarity` und `--source-similarity`
7. Einzelne Regler eines fertigen Presets ändern: `python3 Tools/edit_preset.py "Name" a_cutoff=800 tape_tone=45`. Der passende Klang wird automatisch mitgezogen.
8. Gezielt messen: `./build/NightTests --render-json datei.json --notes 48,55,63 --out x.wav` und dann in Python analysieren. Mit `a_on=false` oder `b_on=false` lässt sich jede Schicht einzeln prüfen.

---

## 3. Die neuen Presets (v5) und ihre Rollen

| Preset | Kategorie | A (Rolle) | B (Rolle) | Besonderes |
|---|---|---|---|---|
| Crystal Keys | Keys | helles, kurzes Hammer-Klavier mit Klick (Körper) | Glocke +1 Okt., LOW CUT 350 Hz (Glanz) | MOOD öffnet Klavier-Filter und Glocken-Helligkeit |
| Night Organ | Keys | hohle Pulswelle + Tastenklick (Charakter) | Sinus +1 Okt. (Fußlage) | freier Rotor (AUTOPAN 5.6 Hz), Chorus, Bandsättigung |
| Particle Haze | Pads | Kornwolke, LOW CUT 300 Hz (Charakter) | dunkle Fläche (Körper, MOOD öffnet sie) | freier Filter-LFO 0.12 Hz, Shimmer, breit |
| Velvet Strings | Pads | weiche Sägen-Ensemble mit langsamem Filter-Einschwingen | Atem-Luft +1 Okt., LOW CUT 1.5 kHz | Streicher-Vibrato, Chorus-Ensemble |
| Glass Mallet | Plucks | klare Glocke mit Klick | kurzer Holz-Körper −1 Okt. | freies Motor-Tremolo 5.2 Hz |
| Vowel Lead | Leads | Formant-Stimme mit Vokal-Gleiten | – | MONO, Glide, verzögertes Vibrato |
| Breath Flute | Leads | hauchige Stimme mit Anblas-Klick | weicher Kern (Soft-Lead-Klang) | MONO, Glide |
| Silk Sub | Bass | Sinus-Sub −1 Okt. (mono) | Mitten-Säge mit Filter-Zupfer, LOW CUT 220 Hz | kein Hall, WIDTH 0, Sättigung |
| Night 808 | Bass | Sinus mit Tonhöhen-Sturz, langes Ausklingen, Klick | obertonreiche Schicht +1 Okt. für Handy-Lautsprecher | kein Hall, starke Bandsättigung, Glide |

Dazu korrigiert durch die Qualitätsprüfung:
- Muffled Grand (hohe Lage)
- Warm Tines (Modulationsrad, jetzt Stereo-Tremolo und Hammer-Klick)
- Psych Tines (Filter)
- Lucid Choir (Formant)
- Soft Lead (Bewegung)
- Dark Pluck (zu dumpf)

---

## 4. Die aggressiven Presets (v5b)

| Preset | Kategorie | Bauart |
|---|---|---|
| Rage Lead | Leads | eine resonante Säge, Filter-Zupfer, Band-Verzerrung 80, MONO mit Glide, Echo |
| Reese Bass | Bass | verstimmte Sägen −1 Okt., Tiefpass 650 Hz, freier Filter-LFO 0.7 Hz, Verzerrung, Sinus-Sub |
| Hard 808 | Bass | Sinus mit Säge-Anteil, Tonhöhen-Sturz +12 st / 45 ms, kurz, Verzerrung 95, Klick |
| Rust Pad | Pads | resonante Sägenwand mit 80 % Unison, freier Phaser 0.12 Hz, Bandsättigung, Sub |
| Square Stab | Plucks | resonanter Puls-Stich mit Filter-Zupfer, Verzerrung, punktiertes Echo, Glanz +1 Okt. |
| Dirty Organ | Keys | weiche Säge mit Unison, Resonanz, Tastenklick, Band-Verzerrung 80, schneller Rotor 6.8 Hz, 16-Fuß-Sinus |

## 5. Die 20 neuen Sounds (v6) und was dabei gelernt wurde

Richtung nach dem Probehören: weich, warm, gehalten (Orgel, Chöre, Flächen, dunkle Leads, Bässe), dazu einige aggressive. Keine Glocken, keine Karplus-Zupfer, keine E-Piano-Zungen.

| Gruppe | neu |
|---|---|
| Keys | Tape Keys, Felt Choir |
| Pads | Angel Choir, Vocal Pad, Metal Dream, Pump Pad, Haunted Pad, Reverse Pad, Deep Drone |
| Plucks | Night Arp, Round Pluck, Glitch Choir, Vox Chop |
| Leads | Whistle Lead, Acid Lead, Shift Lead, Square Lead |
| Bass | Growl Bass, Rubber Bass, Wobble Bass |

Lehren:
- **Nur einen Effekt anders reicht nicht.** Ein vorhandener Klang mit Comb, Pumpen, Stutter oder Reverse fiel in der Ähnlichkeitsprüfung fast immer neben sein Original (Supersaw + Pumpen ~ Trance Saws, Velvet + Reverse ~ Velvet Strings, Square Stab + Stutter ~ Square Stab). Gut funktioniert hat ein eigener Grundklang: Sinus-Schwarm statt Säge zum Pumpen, Chor-Stich statt Puls-Stich zum Zerhacken, hoher Luft-Pad zum Reverse.
- Ein vorhandener Klang als Schicht geht, wenn das Preset sonst klar anders ist: Felt Choir (Klavier + Chor), Whistle Lead (Sinus-Zugriegel + Glide + Echos), Haunted Pad (Ring + Reverse, aber erst ab 40 % Ring).
- Register trennt zuverlässig: Tape Piano eine Oktave höher, Vocal Pad eine Oktave tiefer.
- **Echos ohne Tiefen:** Der Ping-Pong-Eingang hat jetzt einen Hochpass bei 150 Hz. Sonst macht jedes Echo links oder rechts den Bass breit, und die Bass-mono-Stufe kann bei 100 Hz nur −12 dB abziehen.
- **Bass mono bei Leads** wird an der Melodie gemessen, nicht am Akkord. Ein MONO-Lead spielt im Akkord sonst den tiefsten Ton (C2), den er in echt nie spielt.
- Die Bass-mono-Frequenz bleibt bei 140 Hz. Bei 175 Hz klangen tiefe Noten mit Stereo-Verstimmung (BELL, E1) in Mono hörbar verstimmt (7 Cent).
- Kurze Klänge mit Stutter (Glitch Choir) sind sehr leise. Mehr Sustain hilft, wenn der Pegel-Abgleich schon bei +6 dB steht.

## Quellen

- MusicRadar, „10 ways to design better synth patches“ (Effekte veredeln, nicht erschaffen)
- MusicRadar, „8 essential synthesis tips for beginners“ (Schichten, Mitten-Bass + Sub)
- Magnetic Magazine, Diva-Tipps (analoge Verstimmung, Schichten)
- KVR Audio Forum, „5 Advanced Sound Design Techniques“ (Bewegung durch LFOs auf Tonhöhe, Filter, Pan)
- Sound On Sound, „Spicing Up Your Synth Sounds“ (Klick/Rauschstoß am Anfang, erkennbar + abstrakt schichten)
- Steinberg HALion Preset Guideline (Modulationsrad immer belegt, Pegel-Richtwerte, keine Firmen-/Künstlernamen)
- MusicRadar, „How to design an expressive synth patch for performance“ (Anschlag auf beliebige Parameter)
- Designing Sound, „Synthesis Tips for the Non-Synthesist“ (über Lagen, Anschlag und Modulationsrad testen)
- MusicRadar, „6 synth bass mixing tips“ (Bass mono unter 150 Hz)
- MusicRadar, „Better synth bass in 9 easy steps“ (kein Hall/Delay auf Bass)
- Soundtrap, „How To Process Synths“ (Tiefpass glättet, Hochpass gegen Matsch, Sättigung)
- Native Instruments Blog, „How to add warmth to your software synths“ (Bandbreite begrenzen)
- MusicRadar, „Synth skills: how not to lose your synths in the mix“ (trocken bauen, wenig Hall)
- MusicRadar, „20 speedy synth and synthesis tips“ (Sägen + Unison + Hall für Streicher)
- Computer Music, „‘Stereoising’ synths“ (Breite gegen Mono-Tauglichkeit)
- Ableton, „Pad It Out: 10 Ways to Make Distinctive Pad Sounds“ (Unison-Panorama und Phasenprobleme)
- MusicTech, „How to get more control over your mix’s stereo width“ (Haas-Effekt in Mono)
- MusicRadar, „How to get the perfect 808s“ (auf kleinen Systemen prüfen, Sättigung für Obertöne)
- Icon Collective, „808 mixing tips“ (Sinus + Tonhöhen-Hüllkurve, kleine Lautsprecher)
- LiveSchool, „808 tutorial“ (Dreieck für hellere 808)
- Unison Audio, „Transforming your 808s“ (Sub und Mitten getrennt, Sättigung)
- Apple, Vintage Electric Piano (Tremolo: Suitcase stereo, Zungen-Piano der anderen Bauart mono 5.5 Hz; Tine Bell, Damper Noise)
- Attack Magazine, „FM electric piano“ (Klangfarbe an den Anschlag koppeln)
- Syntorial, „Making the Daft Punk Derezzed Synth Lead“ (Puls-Unteroktave, Filter vor Verzerrung, Resonanz)
- Syntorial, „Synth Tutorial: Daft Punk Derezzed“ (Unison und Verzerrung vertragen sich schlecht)
- Beat Kitchen, „Bass Design and the Low End“ (Reese: LFO auf dem Cutoff, Verstimmung 3–20 Cent)
- Native Instruments Blog, „Reese bass“ (zwei Sägen, Tiefpass um 650 Hz)
- Avid, „How to make a Reese bass“ (Key Tracking zurücknehmen)
