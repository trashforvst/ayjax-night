# IDEA – Bericht

Erzeugt mit `NightTests --idea-report`. Je Stil und Skala werden 2.000 Ideen erzeugt. Dabei wechseln Grundton, Länge (2/4/8 Takte), Dichte (0–100) und Mood (Dark/Sad/Hype). Jede Idee hat ihren eigenen Seed.
Jede Melodie ist die beste von 30 Kandidaten.

Spalten:
- **Skala**: Anteil der Ideen, deren Melodietöne alle in der Skala liegen (oder Akkordton der Dur-Dominante sind)
- **AT betont**: Akkordtöne auf den Zählzeiten (Mittel)
- **Sprung**: größter Sprung (Mittel / Maximum, Halbtöne)
- **> Grenze**: Sprünge über der Stilgrenze je 100 Ideen
- **Umfang**: Tonumfang (Mittel / Maximum)
- **Pause**: Pausenanteil Ist / Ziel (Mittel, %)
- **Motiv**: Motiv-Wiederkehr (Mittel, % Ähnlichkeit; ideal 50–85)
- **gleich**: Anteil Tonwiederholungen (Mittel %) / Ideen mit mehr als 2 gleichen Tönen in Folge
- **Schluss**: stabil (Grundton/Terz/Quinte) / Leitton
- **Stimmf.**: Bewegung je Stimme bei Akkordwechseln (Halbtöne)
- **Punkte**: Qualitätswert der gewählten Melodie (Mittel / schlechteste)
- **ms**: Rechenzeit je Idee

| Stil | Skala | Skala | AT betont | Sprung | > Grenze | Umfang | Pause | Motiv | gleich | Schluss | Stimmf. | Punkte | ms |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| CLOUD | Natural Minor | 100.0 % | 98.2 % | 5.3 / 9 | 0.1 | 7.5 / 14 | 51.2 / 50.5 | 68.0 | 13.2 % / 0 | 100.0 % / 0.0 % | 1.53 | 97.1 / 85 | 0.12 |
| CLOUD | Harmonic Minor | 100.0 % | 99.6 % | 5.1 / 7 | 0.0 | 7.4 / 14 | 51.2 / 50.5 | 70.6 | 13.1 % / 0 | 100.0 % / 0.0 % | 1.10 | 97.3 / 87 | 0.11 |
| CLOUD | Phrygian | 100.0 % | 98.4 % | 5.2 / 7 | 0.0 | 7.5 / 14 | 51.2 / 50.5 | 67.7 | 13.4 % / 0 | 100.0 % / 0.0 % | 1.53 | 97.1 / 85 | 0.12 |
| CLOUD | Dorian | 100.0 % | 99.4 % | 5.3 / 7 | 0.0 | 7.6 / 14 | 51.2 / 50.5 | 66.9 | 13.3 % / 0 | 100.0 % / 0.0 % | 1.74 | 97.4 / 85 | 0.12 |
| CLOUD | Minor Pentatonic | 100.0 % | 98.2 % | 5.4 / 9 | 0.1 | 8.0 / 14 | 51.2 / 50.5 | 66.9 | 14.3 % / 2 | 100.0 % / 0.0 % | 1.53 | 96.8 / 85 | 0.12 |
| CLOUD | Major | 100.0 % | 99.6 % | 5.3 / 7 | 0.0 | 7.5 / 14 | 51.2 / 50.5 | 66.6 | 13.3 % / 0 | 100.0 % / 0.0 % | 1.66 | 97.4 / 88 | 0.12 |
| TRAP | Natural Minor | 100.0 % | 97.9 % | 5.4 / 10 | 0.1 | 8.3 / 16 | 48.8 / 42.9 | 67.1 | 12.3 % / 0 | 100.0 % / 0.0 % | 1.41 | 96.6 / 85 | 0.16 |
| TRAP | Harmonic Minor | 100.0 % | 99.4 % | 5.4 / 10 | 0.1 | 8.2 / 16 | 48.8 / 42.9 | 66.4 | 12.2 % / 0 | 100.0 % / 0.0 % | 1.30 | 96.9 / 90 | 0.16 |
| TRAP | Phrygian | 100.0 % | 97.3 % | 5.4 / 10 | 0.1 | 8.2 / 16 | 48.8 / 42.9 | 67.2 | 12.2 % / 0 | 100.0 % / 0.0 % | 1.41 | 96.5 / 85 | 0.16 |
| TRAP | Dorian | 100.0 % | 99.3 % | 5.5 / 12 | 0.2 | 8.3 / 15 | 48.8 / 42.9 | 66.7 | 12.4 % / 0 | 100.0 % / 0.0 % | 1.49 | 96.9 / 89 | 0.16 |
| TRAP | Minor Pentatonic | 100.0 % | 97.8 % | 5.7 / 12 | 0.8 | 8.8 / 17 | 48.8 / 42.9 | 65.7 | 13.9 % / 2 | 100.0 % / 0.0 % | 1.41 | 96.2 / 85 | 0.17 |
| TRAP | Major | 100.0 % | 99.6 % | 5.5 / 10 | 0.2 | 8.3 / 15 | 48.8 / 42.9 | 66.6 | 12.3 % / 0 | 100.0 % / 0.0 % | 1.39 | 97.0 / 90 | 0.17 |
| DRILL | Natural Minor | 100.0 % | 98.7 % | 4.4 / 9 | 0.3 | 7.4 / 14 | 51.2 / 47.9 | 69.8 | 12.7 % / 0 | 100.0 % / 0.0 % | 1.36 | 97.2 / 87 | 0.16 |
| DRILL | Harmonic Minor | 100.0 % | 99.6 % | 4.2 / 9 | 0.5 | 7.3 / 14 | 51.2 / 47.9 | 70.3 | 12.8 % / 0 | 100.0 % / 0.0 % | 1.26 | 97.4 / 90 | 0.14 |
| DRILL | Phrygian | 100.0 % | 98.4 % | 4.3 / 12 | 0.3 | 7.4 / 14 | 51.2 / 47.9 | 69.7 | 12.7 % / 0 | 100.0 % / 0.0 % | 1.43 | 97.2 / 85 | 0.14 |
| DRILL | Dorian | 100.0 % | 96.7 % | 4.3 / 9 | 0.5 | 7.1 / 14 | 51.2 / 47.9 | 68.6 | 12.5 % / 0 | 100.0 % / 0.0 % | 1.67 | 96.9 / 80 | 0.14 |
| DRILL | Minor Pentatonic | 100.0 % | 98.6 % | 4.7 / 10 | 1.6 | 8.0 / 16 | 51.2 / 47.9 | 68.8 | 14.7 % / 1 | 100.0 % / 0.0 % | 1.36 | 96.9 / 86 | 0.14 |
| DRILL | Major | 100.0 % | 99.6 % | 4.3 / 6 | 0.1 | 7.4 / 14 | 51.2 / 47.9 | 70.0 | 12.5 % / 0 | 100.0 % / 0.0 % | 1.16 | 97.4 / 90 | 0.13 |
| EMO | Natural Minor | 100.0 % | 98.7 % | 5.7 / 8 | 0.0 | 8.0 / 14 | 46.9 / 42.9 | 68.7 | 13.1 % / 0 | 100.0 % / 0.0 % | 1.58 | 97.2 / 86 | 0.14 |
| EMO | Harmonic Minor | 100.0 % | 99.5 % | 5.9 / 8 | 0.0 | 8.1 / 14 | 46.9 / 42.9 | 68.6 | 12.8 % / 0 | 100.0 % / 0.0 % | 1.47 | 97.3 / 90 | 0.15 |
| EMO | Phrygian | 100.0 % | 98.7 % | 5.7 / 8 | 0.0 | 8.0 / 14 | 46.9 / 42.9 | 68.4 | 12.9 % / 0 | 100.0 % / 0.0 % | 1.57 | 97.2 / 86 | 0.14 |
| EMO | Dorian | 100.0 % | 99.4 % | 5.7 / 8 | 0.0 | 8.1 / 14 | 46.9 / 42.9 | 68.3 | 13.0 % / 0 | 100.0 % / 0.0 % | 1.61 | 97.3 / 90 | 0.14 |
| EMO | Minor Pentatonic | 100.0 % | 98.6 % | 6.0 / 12 | 0.3 | 8.4 / 15 | 46.9 / 42.9 | 67.1 | 14.3 % / 1 | 100.0 % / 0.0 % | 1.58 | 96.8 / 86 | 0.14 |
| EMO | Major | 100.0 % | 99.6 % | 5.8 / 8 | 0.0 | 8.1 / 14 | 46.9 / 42.9 | 68.5 | 12.8 % / 0 | 100.0 % / 0.0 % | 1.51 | 97.4 / 90 | 0.14 |

## Gesamt (48000 Ideen)

- Melodie ganz in der Skala: 100.0 %
- Akkordtöne auf Zählzeiten: 98.8 %
- größter Sprung: Mittel 5.2, Maximum 12 Halbtöne; Sprünge über der Stilgrenze: 107
- Tonumfang: Mittel 7.9, Maximum 17 Halbtöne
- Pausenanteil: 49.5 % (Ziel im Mittel 46.0 %)
- Motiv-Wiederkehr: 68.1 %
- Tonwiederholungen: 13.0 % der Übergänge; Ideen mit mehr als 2 gleichen Tönen in Folge: 6
- Schluss stabil: 100.0 %, auf dem Leitton: 0
- Stimmführung: 1.46 Halbtöne je Stimme und Wechsel
- Qualitätswert: Mittel 97.1, schlechteste Idee 80
