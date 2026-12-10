// IDEA – Musik-Kern: Theorie, Voicings/Stimmführung, Seeds und Sperren, Determinismus, Melodie-Regeln, Bericht.
#include "TestUtil.h"
#include "music/idea/DefaultProfiles.h"
#include "music/idea/Generator.h"
#include "music/idea/Theory.h"

#include <chrono>

namespace test
{
    using namespace ayx::idea;

    namespace
    {
        Settings settingsFor (int style, Scale sc, int index)
        {
            Settings s;
            s.style = style;
            s.scale = sc;
            s.root = (index * 5) % 12;
            s.bars = index % 3 == 0 ? 2 : (index % 3 == 1 ? 4 : 8);
            s.density = (index * 37) % 101;
            s.mood = static_cast<Mood> (index % 3);
            return s;
        }

        juce::String pcList (const std::vector<int>& v)
        {
            juce::String s;
            for (int x : v) s << x << " ";
            return s.trim();
        }

        bool samePcs (std::vector<int> a, std::vector<int> b)
        {
            std::sort (a.begin(), a.end()); std::sort (b.begin(), b.end());
            return a == b;
        }

        // Fingerabdrücke fester Ideen: müssen auf Linux und Windows gleich sein (Determinismus über Systeme)
        struct Golden { int style; Scale scale; int root, bars, density; Mood mood; std::uint32_t seed; std::uint64_t print; };
        const Golden golden[] = {
            { 0, Scale::NaturalMinor, 0, 4, 50, Mood::Dark, 4821, 0x5352a371d478ebe4ull },
            { 1, Scale::HarmonicMinor, 9, 8, 70, Mood::Hype, 1, 0x926f0da3c8c62e4full },
            { 2, Scale::Phrygian, 4, 4, 30, Mood::Dark, 777, 0x03c0e17397c4434full },
            { 3, Scale::Dorian, 2, 2, 60, Mood::Sad, 99999, 0xecc4eae3836601b7ull },
            { 1, Scale::MinorPenta, 7, 4, 40, Mood::Sad, 12345, 0xecbde4173b71c639ull },
            { 3, Scale::Major, 5, 8, 50, Mood::Hype, 31, 0x2179dc36448997aeull },
        };
    }

    void ideaTests (Ctx& ctx)
    {
        const auto& pr = defaultProfiles();

        ctx.begin ("IDEA: Profile");
        ctx.check (pr.styles.size() == 4 && pr.styleIndex ("CLOUD") == 0 && pr.styleIndex ("TRAP") == 1 && pr.styleIndex ("DRILL") == 2 && pr.styleIndex ("EMO") == 3,
                   "Profildatei geladen: CLOUD, TRAP, DRILL, EMO");
        ctx.check (pr.candidates == 30, "Qualitaetsfilter vergleicht 30 Kandidaten");
        {
            Profiles bad;
            std::string err;
            ctx.check (! bad.load ("{ \"styles\": [ { \"name\": \"X\" ", &err) && err.length() > 0, "kaputte Profildatei wird erkannt (" + juce::String (err) + ")");
        }

        ctx.begin ("IDEA: Skalen und Akkorde");
        {
            const std::vector<std::vector<int>> want { { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 8, 11 }, { 0, 1, 3, 5, 7, 8, 10 },
                                                      { 0, 2, 3, 5, 7, 9, 10 }, { 0, 3, 5, 7, 10 }, { 0, 2, 4, 5, 7, 9, 11 } };
            for (int k = 0; k < 6; ++k)
                ctx.check (scaleSteps (static_cast<Scale> (k)) == want[static_cast<size_t> (k)], juce::String ("Skala ") + scaleName (static_cast<Scale> (k)) + ": Intervalle stimmen");
            // Dreiklangsqualitäten: natürlich Moll m dim M m m M M, Dur M m m M M m dim, harmonisch Moll: v Dur, III übermäßig
            const int nm[] = { 0, 2, 1, 0, 0, 1, 1 }, maj[] = { 1, 0, 0, 1, 1, 0, 2 };
            bool okNm = true, okMaj = true;
            for (int d = 0; d < 7; ++d)
            {
                okNm = okNm && triadQuality (d, 0, Scale::NaturalMinor) == nm[d];
                okMaj = okMaj && triadQuality (d, 0, Scale::Major) == maj[d];
            }
            ctx.check (okNm, "natuerlich Moll: i ii° III iv v VI VII");
            ctx.check (okMaj, "Dur: I ii iii IV V vi vii°");
            ctx.check (triadQuality (4, 0, Scale::HarmonicMinor) == 1 && triadQuality (2, 0, Scale::HarmonicMinor) == 3, "harmonisch Moll: V Dur, III+ uebermaessig");
            ctx.check (triadQuality (1, 0, Scale::Phrygian) == 1, "phrygisch: bII Dur");
            ctx.check (triadQuality (3, 0, Scale::Dorian) == 1, "dorisch: IV Dur");

            // Akkordtöne (C-Moll)
            ctx.check (samePcs (chordTones (0, ChordKind::Triad, 0, Scale::NaturalMinor), { 0, 3, 7 }), "Cm Dreiklang = C Eb G");
            ctx.check (samePcs (chordTones (0, ChordKind::Seventh, 0, Scale::NaturalMinor), { 0, 3, 7, 10 }), "Cm7 = C Eb G Bb");
            ctx.check (samePcs (chordTones (0, ChordKind::Add9, 0, Scale::NaturalMinor), { 0, 3, 7, 2 }), "Cm add9 = C Eb G D");
            ctx.check (samePcs (chordTones (0, ChordKind::Sus2, 0, Scale::NaturalMinor), { 0, 2, 7 }), "Csus2 = C D G");
            ctx.check (samePcs (chordTones (0, ChordKind::NoFifth, 0, Scale::NaturalMinor), { 0, 3, 10 }), "Cm7 ohne Quinte = C Eb Bb");
            ctx.check (samePcs (chordTones (5, ChordKind::Seventh, 0, Scale::NaturalMinor), { 8, 0, 3, 7 }), "VI7 in C-Moll = Ab C Eb G (Abmaj7)");
            ctx.check (samePcs (chordTones (6, ChordKind::Triad, 0, Scale::NaturalMinor), { 10, 2, 5 }), "VII in C-Moll = Bb D F");
            Chord c; c.rootPc = 8; c.kind = ChordKind::Seventh; c.tones = chordTones (5, ChordKind::Seventh, 0, Scale::NaturalMinor);
            ctx.check (chordSymbol (c) == "Abmaj7", "Akkordname: " + juce::String (chordSymbol (c)));
            c.rootPc = 0; c.kind = ChordKind::Seventh; c.tones = chordTones (0, ChordKind::Seventh, 0, Scale::NaturalMinor);
            ctx.check (chordSymbol (c) == "Cm7", "Akkordname: " + juce::String (chordSymbol (c)));
            // Moll-Pentatonik: Akkorde aus natürlich Moll, Melodie pentatonisch
            ctx.check (harmonyScaleSteps (Scale::MinorPenta) == scaleSteps (Scale::NaturalMinor), "Pentatonik: Akkorde aus natuerlich Moll");
        }

        ctx.begin ("IDEA: Voicings und Stimmfuehrung");
        {
            // Stimmführung: Cm -> Ab -> Eb -> Bb in enger Lage bewegt sich wenig
            std::vector<int> prev;
            int moveSum = 0, voices = 0;
            bool inReg = true;
            for (int d : { 0, 5, 2, 6, 0 })
            {
                auto v = voiceChord (chordTones (d, ChordKind::Triad, 0, Scale::NaturalMinor), ChordKind::Triad, degreePc (d, 0, Scale::NaturalMinor), prev, 48, 72);
                for (int p : v) inReg = inReg && p >= 48 && p <= 72;
                if (! prev.empty()) { moveSum += voiceMovement (prev, v); voices += 3; }
                prev = v;
            }
            ctx.check (inReg, "i-VI-III-VII: alle Voicings im Register C3-C5");
            ctx.check (moveSum <= 3 * voices / 2 + 1, "i-VI-III-VII-i: Stimmen bewegen sich im Schnitt " + juce::String (static_cast<double> (moveSum) / voices, 2) + " Halbtoene (<= 1.5)");
            const auto open = voiceChord ({ 0, 3, 7 }, ChordKind::Open, 0, {}, 48, 72);
            ctx.check (open.size() == 3 && open.back() - open.front() >= 13 && pitchClass (open.front()) == 0, "offene Lage: Grundton unten, weiter als eine Oktave (" + pcList (open) + ")");
            const auto dark = voiceChord (chordTones (0, ChordKind::Dark, 0, Scale::NaturalMinor), ChordKind::Dark, 0, {}, 48, 72);
            ctx.check (! dark.empty() && pitchClass (dark.front()) == 0, "dark voicing: Grundton in der Tiefe (" + pcList (dark) + ")");

            // über viele Ideen
            int ideas = 0, regOk = 0, tonesOk = 0, avgSumX10 = 0, worst = 0;
            for (int style = 0; style < 4; ++style)
                for (int k = 0; k < 150; ++k)
                {
                    const auto idea = generate (settingsFor (style, static_cast<Scale> (k % 6), k), Key::single (static_cast<std::uint32_t> (k + 1)), pr);
                    const auto cs = chordStats (idea, pr);
                    ++ideas;
                    if (cs.inRegister) ++regOk;
                    if (cs.tonesCorrect) ++tonesOk;
                    avgSumX10 += cs.avgMovePerVoiceX10;
                    if (cs.avgMovePerVoiceX10 > 45 && juce::SystemStats::getEnvironmentVariable ("IDEA_DEBUG", {}).isNotEmpty())
                    {
                        std::printf ("      schlecht: Stil %d Skala %d Seed %d bewegt %d/10:", style, k % 6, k + 1, cs.avgMovePerVoiceX10);
                        for (const auto& ch : idea.chords) std::printf (" [%s %s: %s]", chordSymbol (ch).c_str(), chordKindName (ch.kind), pcList (ch.voicing).toRawUTF8());
                        std::printf ("\n");
                    }
                    worst = std::max (worst, cs.avgMovePerVoiceX10);
                }
            ctx.check (regOk == ideas, "600 Ideen: alle Akkorde im Register (" + juce::String (regOk) + "/" + juce::String (ideas) + ")");
            ctx.check (tonesOk == ideas, "600 Ideen: Voicings enthalten genau die Akkordtoene");
            ctx.check (avgSumX10 / ideas <= 25, "600 Ideen: Bewegung je Stimme im Schnitt " + juce::String (avgSumX10 / ideas / 10.0, 1) + " Halbtoene (<= 2.5)");
            ctx.check (worst <= 45, "600 Ideen: schlechteste Idee " + juce::String (worst / 10.0, 1) + " Halbtoene je Stimme (<= 4.5)");
        }

        ctx.begin ("IDEA: Seeds, Sperren, Laengen");
        {
            Key k;
            ctx.check (Key::fromString ("4821", k) && k == Key::single (4821) && k.toString() == "4821", "Seed 4821 lesen und schreiben");
            ctx.check (Key::fromString ("4821.1033.4821.17", k) && k.melody == 1033 && k.bass == 17 && k.toString() == "4821.1033.4821.17", "Seed mit Bereichen: 4821.1033.4821.17");
            ctx.check (! Key::fromString ("abc", k) && ! Key::fromString ("1.2.3", k) && ! Key::fromString ("123456", k), "falsche Seeds werden abgelehnt");

            const Settings s = settingsFor (1, Scale::NaturalMinor, 4);
            const auto a = generate (s, Key::single (4821), pr);
            const auto b = generate (s, Key::single (4821), pr);
            ctx.check (a == b && fingerprint (a) == fingerprint (b), "gleicher Seed + gleiche Einstellungen = gleiche Idee");

            Key km = Key::single (4821); km.melody = 1033;
            const auto m = generate (s, km, pr);
            bool sameStarts = m.melody.size() == a.melody.size();
            for (size_t i = 0; sameStarts && i < m.melody.size(); ++i) sameStarts = m.melody[i].start == a.melody[i].start;
            ctx.check (m.chords == a.chords && m.chordNotes == a.chordNotes && m.bass == a.bass && sameStarts && m.melody != a.melody,
                       "Nur Melodie neu: Akkorde, Begleitung, Bass und Rhythmus bleiben, Toene aendern sich");
            Key kr = Key::single (4821); kr.rhythm = 55;
            const auto r = generate (s, kr, pr);
            ctx.check (r.chords == a.chords && r.bass == a.bass && (r.chordNotes != a.chordNotes || r.melody != a.melody), "Nur Rhythmus neu: Akkorde und Bass bleiben");
            Key kc = Key::single (4821); kc.chords = 9;
            const auto c = generate (s, kc, pr);
            ctx.check (c.chords != a.chords, "Nur Akkorde neu: andere Akkorde");
            Key kb = Key::single (4821); kb.bass = 9;
            const auto bb = generate (s, kb, pr);
            ctx.check (bb.chords == a.chords && bb.melody == a.melody && bb.chordNotes == a.chordNotes, "Bass neu: Akkorde, Melodie, Begleitung bleiben");

            int distinct = 0;
            std::vector<std::uint64_t> seen;
            for (std::uint32_t sd = 1; sd <= 200; ++sd)
            {
                const auto x = generate (s, Key::single (sd), pr);
                const auto f = fingerprint (x);
                if (std::find (seen.begin(), seen.end(), f) == seen.end()) { seen.push_back (f); ++distinct; }
            }
            ctx.check (distinct >= 195, "200 Seeds: " + juce::String (distinct) + " verschiedene Ideen");

            bool lenOk = true;
            for (int bars : { 2, 4, 8 })
                for (int style = 0; style < 4; ++style)
                {
                    Settings t = settingsFor (style, Scale::NaturalMinor, 1);
                    t.bars = bars;
                    const auto x = generate (t, Key::single (77), pr);
                    int pos = 0;
                    for (const auto& ch : x.chords) { lenOk = lenOk && ch.start == pos; pos += ch.length; }
                    lenOk = lenOk && pos == bars * ticksPerBar;
                    for (const auto* list : { &x.chordNotes, &x.melody, &x.bass })
                        for (const auto& n : *list) lenOk = lenOk && n.start >= 0 && n.length > 0 && n.start + n.length <= bars * ticksPerBar;
                    for (const auto& n : x.bass) lenOk = lenOk && n.pitch >= 24 && n.pitch <= 36;
                }
            ctx.check (lenOk, "2/4/8 Takte: Akkorde decken die Idee lueckenlos, alle Noten in der Idee, Bass C1-C2");
        }

        ctx.begin ("IDEA: Determinismus ueber Systeme");
        {
            bool all = true;
            for (const auto& g : golden)
            {
                Settings s;
                s.style = g.style; s.scale = g.scale; s.root = g.root; s.bars = g.bars; s.density = g.density; s.mood = g.mood;
                const auto f = fingerprint (generate (s, Key::single (g.seed), pr));
                if (f != g.print)
                {
                    all = false;
                    std::printf ("      Fingerabdruck Stil %d Seed %u: 0x%016llxull\n", g.style, g.seed, static_cast<unsigned long long> (f));
                }
            }
            ctx.check (all, "6 feste Ideen haben den festen Fingerabdruck (gleich auf Linux und Windows)");
        }

        ctx.begin ("IDEA: Melodie-Regeln (je Stil 300 Ideen)");
        for (int style = 0; style < 4; ++style)
        {
            int n = 0, inScaleAll = 0, ctSum = 0, stable = 0, over = 0, sameRun3 = 0, rangeMax = 0, leapMax = 0, regOk = 0;
            for (int k = 0; k < 300; ++k)
            {
                const auto idea = generate (settingsFor (style, static_cast<Scale> (k % 6), k), Key::single (static_cast<std::uint32_t> (1000 + k)), pr);
                const auto m = melodyStats (idea, pr);
                ++n;
                if (m.inScalePct == 100) ++inScaleAll;
                ctSum += m.chordToneStrongPct;
                if (m.stableEnd) ++stable;
                over += m.leapsOverLimit;
                if (m.maxSameRun > 2) ++sameRun3;
                rangeMax = std::max (rangeMax, m.range);
                leapMax = std::max (leapMax, m.maxLeap);
                const auto& st = pr.styles[static_cast<size_t> (style)];
                const int shift = pr.moods[static_cast<size_t> (idea.settings.mood)].registerShift;
                bool reg = true;
                for (const auto& nt : idea.melody) reg = reg && nt.pitch >= st.melody.lowestNote + shift && nt.pitch <= st.melody.highestNote + shift;
                if (reg) ++regOk;
            }
            const juce::String nm = pr.styles[static_cast<size_t> (style)].name;
            ctx.check (inScaleAll == n, nm + ": alle Toene in der Skala (" + juce::String (inScaleAll) + "/" + juce::String (n) + ")");
            ctx.check (ctSum / n >= 85, nm + ": Akkordtoene auf Zaehlzeiten " + juce::String (ctSum / n) + " % (>= 85)");
            ctx.check (stable == n, nm + ": Schluss auf Grundton/Terz/Quinte (" + juce::String (stable) + "/" + juce::String (n) + ")");
            ctx.check (leapMax <= 12 && over <= n / 20, nm + ": groesster Sprung " + juce::String (leapMax) + " Halbtoene, " + juce::String (over) + " ueber der Stilgrenze");
            ctx.check (sameRun3 <= n / 50, nm + ": mehr als 2 gleiche Toene hintereinander in " + juce::String (sameRun3) + " Ideen");
            ctx.check (rangeMax <= 19, nm + ": groesster Tonumfang " + juce::String (rangeMax) + " Halbtoene");
            ctx.check (regOk == n, nm + ": Melodie im Register");
        }
    }

    // --idea-report: 2000 Ideen je Stil und Skala, Kennzahlen als Markdown
    void ideaReport (const juce::File& out)
    {
        const auto& pr = defaultProfiles();
        juce::String md;
        md << "# IDEA – Bericht\n\n"
           << "Erzeugt mit `NightTests --idea-report`. Je Stil und Skala werden 2.000 Ideen erzeugt. Dabei wechseln Grundton, Länge (2/4/8 Takte), Dichte (0–100) und Mood (Dark/Sad/Hype). Jede Idee hat ihren eigenen Seed.\n"
           << "Jede Melodie ist die beste von " << pr.candidates << " Kandidaten.\n\n"
           << "Spalten:\n"
           << "- **Skala**: Anteil der Ideen, deren Melodietöne alle in der Skala liegen (oder Akkordton der Dur-Dominante sind)\n"
           << "- **AT betont**: Akkordtöne auf den Zählzeiten (Mittel)\n"
           << "- **Sprung**: größter Sprung (Mittel / Maximum, Halbtöne)\n"
           << "- **> Grenze**: Sprünge über der Stilgrenze je 100 Ideen\n"
           << "- **Umfang**: Tonumfang (Mittel / Maximum)\n"
           << "- **Pause**: Pausenanteil Ist / Ziel (Mittel, %)\n"
           << "- **Motiv**: Motiv-Wiederkehr (Mittel, % Ähnlichkeit; ideal 50–85)\n"
           << "- **gleich**: Anteil Tonwiederholungen (Mittel %) / Ideen mit mehr als 2 gleichen Tönen in Folge\n"
           << "- **Schluss**: stabil (Grundton/Terz/Quinte) / Leitton\n"
           << "- **Stimmf.**: Bewegung je Stimme bei Akkordwechseln (Halbtöne)\n"
           << "- **Punkte**: Qualitätswert der gewählten Melodie (Mittel / schlechteste)\n"
           << "- **ms**: Rechenzeit je Idee\n\n"
           << "| Stil | Skala | Skala | AT betont | Sprung | > Grenze | Umfang | Pause | Motiv | gleich | Schluss | Stimmf. | Punkte | ms |\n"
           << "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
        const int N = 2000;
        struct Tot { long long ideas = 0, inScale = 0, ct = 0, leap = 0, leapMax = 0, over = 0, range = 0, rangeMax = 0, rest = 0, restT = 0, motif = 0,
                     same = 0, sameRun = 0, stable = 0, lead = 0, voiceX10 = 0, score = 0, scoreMin = 100; double ms = 0; };
        Tot all;
        for (size_t style = 0; style < pr.styles.size(); ++style)
            for (int sc = 0; sc < static_cast<int> (Scale::count); ++sc)
            {
                Tot t;
                const auto t0 = std::chrono::steady_clock::now();
                for (int k = 0; k < N; ++k)
                {
                    const auto idea = generate (settingsFor (static_cast<int> (style), static_cast<Scale> (sc), k), Key::single (static_cast<std::uint32_t> (k * 7 + 3)), pr);
                    const auto m = melodyStats (idea, pr);
                    const auto cs = chordStats (idea, pr);
                    ++t.ideas;
                    t.inScale += m.inScalePct == 100 ? 1 : 0;
                    t.ct += m.chordToneStrongPct;
                    t.leap += m.maxLeap; t.leapMax = std::max<long long> (t.leapMax, m.maxLeap);
                    t.over += m.leapsOverLimit;
                    t.range += m.range; t.rangeMax = std::max<long long> (t.rangeMax, m.range);
                    t.rest += m.restPct; t.restT += m.restTargetPct;
                    t.motif += m.motifReturnPct;
                    t.same += m.sameTransitionsPct; t.sameRun += m.maxSameRun > 2 ? 1 : 0;
                    t.stable += m.stableEnd ? 1 : 0; t.lead += m.leadingToneEnd ? 1 : 0;
                    t.voiceX10 += cs.avgMovePerVoiceX10;
                    t.score += idea.score.total; t.scoreMin = std::min<long long> (t.scoreMin, idea.score.total);
                }
                t.ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count() / N;
                auto avg = [&] (long long v) { return juce::String (static_cast<double> (v) / static_cast<double> (t.ideas), 1); };
                auto pct = [&] (long long v) { return juce::String (static_cast<double> (v) * 100.0 / static_cast<double> (t.ideas), 1) + " %"; };
                md << "| " << pr.styles[style].name << " | " << scaleName (static_cast<Scale> (sc)) << " | " << pct (t.inScale) << " | " << avg (t.ct) << " % | "
                   << avg (t.leap) << " / " << t.leapMax << " | " << juce::String (static_cast<double> (t.over) * 100.0 / static_cast<double> (t.ideas), 1) << " | "
                   << avg (t.range) << " / " << t.rangeMax << " | " << avg (t.rest) << " / " << avg (t.restT) << " | " << avg (t.motif) << " | "
                   << avg (t.same) << " % / " << t.sameRun << " | " << pct (t.stable) << " / " << pct (t.lead) << " | "
                   << juce::String (static_cast<double> (t.voiceX10) / 10.0 / static_cast<double> (t.ideas), 2) << " | "
                   << avg (t.score) << " / " << t.scoreMin << " | " << juce::String (t.ms, 2) << " |\n";
                std::printf ("%s %s fertig\n", pr.styles[style].name.c_str(), scaleName (static_cast<Scale> (sc)));
                all.ideas += t.ideas; all.inScale += t.inScale; all.ct += t.ct; all.leap += t.leap; all.leapMax = std::max (all.leapMax, t.leapMax);
                all.over += t.over; all.range += t.range; all.rangeMax = std::max (all.rangeMax, t.rangeMax); all.rest += t.rest; all.restT += t.restT;
                all.motif += t.motif; all.same += t.same; all.sameRun += t.sameRun; all.stable += t.stable; all.lead += t.lead; all.voiceX10 += t.voiceX10;
                all.score += t.score; all.scoreMin = std::min (all.scoreMin, t.scoreMin); all.ms += t.ms;
            }
        auto avgA = [&] (long long v) { return juce::String (static_cast<double> (v) / static_cast<double> (all.ideas), 1); };
        md << "\n## Gesamt (" << all.ideas << " Ideen)\n\n"
           << "- Melodie ganz in der Skala: " << juce::String (static_cast<double> (all.inScale) * 100.0 / static_cast<double> (all.ideas), 1) << " %\n"
           << "- Akkordtöne auf Zählzeiten: " << avgA (all.ct) << " %\n"
           << "- größter Sprung: Mittel " << avgA (all.leap) << ", Maximum " << all.leapMax << " Halbtöne; Sprünge über der Stilgrenze: " << all.over << "\n"
           << "- Tonumfang: Mittel " << avgA (all.range) << ", Maximum " << all.rangeMax << " Halbtöne\n"
           << "- Pausenanteil: " << avgA (all.rest) << " % (Ziel im Mittel " << avgA (all.restT) << " %)\n"
           << "- Motiv-Wiederkehr: " << avgA (all.motif) << " %\n"
           << "- Tonwiederholungen: " << avgA (all.same) << " % der Übergänge; Ideen mit mehr als 2 gleichen Tönen in Folge: " << all.sameRun << "\n"
           << "- Schluss stabil: " << juce::String (static_cast<double> (all.stable) * 100.0 / static_cast<double> (all.ideas), 1) << " %, auf dem Leitton: " << all.lead << "\n"
           << "- Stimmführung: " << juce::String (static_cast<double> (all.voiceX10) / 10.0 / static_cast<double> (all.ideas), 2) << " Halbtöne je Stimme und Wechsel\n"
           << "- Qualitätswert: Mittel " << avgA (all.score) << ", schlechteste Idee " << all.scoreMin << "\n";
        out.replaceWithText (md);
        std::printf ("%s", md.toRawUTF8());
    }
}
