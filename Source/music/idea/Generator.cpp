#include "Generator.h"
#include "Theory.h"

#include <algorithm>
#include <cstdlib>
#include <cstdio>

namespace ayx::idea
{
    // ------------------------------------------------------------------------------------------------------------
    // Key und Prüfsumme
    // ------------------------------------------------------------------------------------------------------------
    std::string Key::toString() const
    {
        if (chords == melody && chords == rhythm && chords == bass) return std::to_string (chords);
        return std::to_string (chords) + "." + std::to_string (melody) + "." + std::to_string (rhythm) + "." + std::to_string (bass);
    }

    bool Key::fromString (const std::string& text, Key& out)
    {
        std::vector<std::uint32_t> parts;
        std::uint64_t cur = 0;
        bool any = false;
        for (char c : text)
        {
            if (c >= '0' && c <= '9')
            {
                cur = cur * 10 + static_cast<std::uint64_t> (c - '0');
                if (cur > maxSeed) return false;
                any = true;
            }
            else if (c == '.' || c == '-')
            {
                if (! any) return false;
                parts.push_back (static_cast<std::uint32_t> (cur));
                cur = 0; any = false;
            }
            else if (c != ' ') return false;
        }
        if (! any) return false;
        parts.push_back (static_cast<std::uint32_t> (cur));
        if (parts.size() == 1) { out = Key::single (parts[0]); return true; }
        if (parts.size() != 4) return false;
        out = { parts[0], parts[1], parts[2], parts[3] };
        return true;
    }

    std::uint64_t fingerprint (const Idea& idea) noexcept
    {
        std::uint64_t h = 0xcbf29ce484222325ull;
        auto add = [&h] (long long v)
        {
            auto u = static_cast<std::uint64_t> (v);
            for (int k = 0; k < 8; ++k) { h ^= (u & 0xff); h *= 0x100000001b3ull; u >>= 8; }
        };
        add (idea.bars);
        for (const auto& c : idea.chords) { add (c.start); add (c.length); add (c.degree); add (static_cast<int> (c.kind)); for (int v : c.voicing) add (v); }
        for (const auto* list : { &idea.chordNotes, &idea.melody, &idea.bass })
        {
            add (static_cast<long long> (list->size()));
            for (const auto& n : *list) { add (n.start); add (n.length); add (n.pitch); add (n.velocity); add (n.slide ? 1 : 0); }
        }
        return h;
    }

    const Chord* chordAt (const Idea& idea, int tick) noexcept
    {
        for (const auto& c : idea.chords) if (tick >= c.start && tick < c.start + c.length) return &c;
        return idea.chords.empty() ? nullptr : &idea.chords.back();
    }

    namespace
    {
        int clampInt (int v, int a, int b) noexcept { return v < a ? a : (v > b ? b : v); }
        int sgn (int v) noexcept { return v > 0 ? 1 : (v < 0 ? -1 : 0); }

        bool hasPc (const std::vector<int>& pcs, int pc) noexcept { return std::find (pcs.begin(), pcs.end(), pitchClass (pc)) != pcs.end(); }

        // --------------------------------------------------------------------------------------------------------
        // Akkorde
        // --------------------------------------------------------------------------------------------------------
        bool progressionUsable (const Progression& p, int root, Scale sc)
        {
            for (int d : p.degrees)
            {
                const int q = triadQuality (d, root, sc);
                if (q >= 2) return false;           // keine verminderten/übermäßigen Dreiklänge
            }
            return true;
        }

        void buildChords (Idea& idea, const StyleProfile& st, const MoodRules& mood)
        {
            const Settings& s = idea.settings;
            Rng rng (mixSeed (idea.key.chords, 0xC4, static_cast<std::uint64_t> (s.style * 7 + static_cast<int> (s.mood))));
            const auto& list = s.scale == Scale::Major ? st.progressionsMajor : st.progressions;
            std::vector<int> w;
            for (const auto& p : list)
                w.push_back (progressionUsable (p, s.root, s.scale) ? p.weight * p.moodWeight[static_cast<size_t> (s.mood)] : 0);
            int pick = rng.weighted (w);
            Progression fallback;
            fallback.degrees = s.scale == Scale::Major ? std::vector<int> { 5, 3, 0, 4 } : std::vector<int> { 0, 5, 2, 6 };
            const Progression& prog = pick >= 0 ? list[static_cast<size_t> (pick)] : fallback;

            // Dauern in halben Takten
            std::vector<int> dur = prog.halfBars;
            if (dur.empty()) dur.assign (prog.degrees.size(), 2);
            std::array<int, 3> hw = st.harmonicRhythm;
            if (idea.bars == 2) hw[1] = 0;                                     // doppelt so lang passt nicht in 2 Takte
            const int mode = std::max (0, rng.weighted (hw));
            for (int& d : dur) d = mode == 1 ? d * 2 : (mode == 2 ? std::max (1, d / 2) : d);

            const int total = idea.bars * 2;
            std::vector<std::pair<int, int>> seq;                              // (Stufe, halbe Takte)
            int pos = 0, round = 0;
            while (pos < total)
            {
                for (size_t k = 0; k < prog.degrees.size() && pos < total; ++k)
                {
                    int deg = prog.degrees[k];
                    // 8 Takte: im zweiten Durchgang am Ende eine Wendung (Dominante oder VII), wenn es passt
                    const bool lastOfRound = k + 1 == prog.degrees.size();
                    if (round == 1 && lastOfRound && rng.chance (45))
                    {
                        const int alt = rng.chance (50) ? 4 : 6;
                        if (triadQuality (alt, s.root, s.scale) < 2 && alt != deg) deg = alt;
                    }
                    const int len = std::min (dur[k], total - pos);
                    seq.push_back ({ deg, len });
                    pos += len;
                }
                ++round;
            }

            // Akkordtyp: eine Grundfarbe für die Idee, einzelne Akkorde weichen ab
            std::array<int, static_cast<size_t> (ChordKind::count)> kw {};
            for (size_t k = 0; k < kw.size(); ++k) kw[k] = st.chordKinds[k] * mood.chordKinds[k] / 100;
            const int baseKind = std::max (0, rng.weighted (kw));
            const bool minorish = s.scale != Scale::Major;
            const bool majorDominant = minorish && rng.chance (mood.majorDominant);

            std::vector<int> prev;
            const int lo = st.chordLow + mood.registerShift, hi = st.chordHigh + mood.registerShift;
            pos = 0;
            for (const auto& [deg, len] : seq)
            {
                Chord c;
                c.start = pos * ticksPerBar / 2;
                c.length = len * ticksPerBar / 2;
                c.degree = deg;
                c.kind = static_cast<ChordKind> (rng.chance (25) ? std::max (0, rng.weighted (kw)) : baseKind);
                c.rootPc = degreePc (deg, s.root, s.scale);
                c.tones = chordTones (deg, c.kind, s.root, s.scale);
                // Hype/Sad: Stufe v als Dur-Dreiklang (Leitton) - "Skalenwahl" Richtung harmonisch Moll
                if (majorDominant && deg == 4 && triadQuality (deg, s.root, s.scale) == 0)
                    for (int& t : c.tones) if (t == pitchClass (c.rootPc + 3)) t = pitchClass (c.rootPc + 4);
                c.voicing = voiceChord (c.tones, c.kind, c.rootPc, prev, lo, hi);
                // offene/dunkle Lage verlangt den Grundton unten: springt dadurch alles parallel (> 4 Halbtöne je Stimme),
                // für diesen Akkord die enge Lage derselben Töne nehmen
                if (! prev.empty() && ! c.voicing.empty() && (c.kind == ChordKind::Open || c.kind == ChordKind::Dark)
                    && voiceMovement (prev, c.voicing) > 4 * static_cast<int> (c.voicing.size()))
                {
                    const auto close = voiceChord (c.tones, ChordKind::Seventh, c.rootPc, prev, lo, hi);
                    if (! close.empty() && voiceMovement (prev, close) < voiceMovement (prev, c.voicing)) c.voicing = close;
                }
                if (c.voicing.empty()) c.voicing = voiceChord (c.tones, ChordKind::Triad, c.rootPc, prev, lo, hi);
                prev = c.voicing;
                idea.chords.push_back (c);
                pos += len;
            }
        }

        // Begleitung nach Muster (Rhythmus-Seed)
        void buildComp (Idea& idea, const StyleProfile& st)
        {
            Rng rng (mixSeed (idea.key.rhythm, 0xC0, static_cast<std::uint64_t> (idea.settings.style)));
            std::vector<int> w;
            for (const auto& p : st.chordPatterns) w.push_back (p.weight);
            const auto& pat = st.chordPatterns[static_cast<size_t> (std::max (0, rng.weighted (w)))].steps;
            const int steps = idea.bars * stepsPerBar;

            struct Ev { int step = 0, end = -1; std::vector<int> pitches; int vel = 76; };
            std::vector<Ev> evs;
            std::vector<bool> chordHit (idea.chords.size(), false);
            int prevChord = -1;
            auto closeOpen = [&evs] (int sIdx) { if (! evs.empty() && evs.back().end < 0) evs.back().end = sIdx; };
            for (int sIdx = 0; sIdx < steps; ++sIdx)
            {
                const Chord* c = chordAt (idea, sIdx * ticksPerStep);
                const int ci = static_cast<int> (c - idea.chords.data());
                const bool change = ci != prevChord;
                prevChord = ci;
                char ch = pat[static_cast<size_t> (sIdx % stepsPerBar)];
                if (change && ch == '-') ch = 'x';                  // neuer Akkord unter gehaltenem Muster: neu anschlagen
                if (change) closeOpen (sIdx);                       // ein Anschlag klingt höchstens bis zum Akkordwechsel
                const auto& v = c->voicing;
                if (ch == 'x' || ch == 'r' || (ch >= '0' && ch <= '4'))
                {
                    closeOpen (sIdx);
                    Ev e;
                    e.step = sIdx;
                    if (ch == 'x') e.pitches = v;
                    else if (ch == 'r') e.pitches = { v[static_cast<size_t> (rng.below (static_cast<int> (v.size())))] };
                    else e.pitches = { v[static_cast<size_t> ((ch - '0') % static_cast<int> (v.size()))] };
                    e.vel = (sIdx % stepsPerBar == 0) ? 84 : ((sIdx % 4 == 0) ? 78 : 70);
                    evs.push_back (e);
                    chordHit[static_cast<size_t> (ci)] = true;
                }
                else if (ch == '.') closeOpen (sIdx);
            }
            closeOpen (steps);
            // Akkord ohne Anschlag (Muster beginnt mit Pause): einmal am Anfang anschlagen
            for (size_t k = 0; k < idea.chords.size(); ++k)
            {
                if (chordHit[k]) continue;
                const auto& c = idea.chords[k];
                for (int p : c.voicing) idea.chordNotes.push_back ({ c.start, std::min (c.length, ticksPerBar / 2) - 4, p, 76, false });
            }
            for (const auto& e : evs)
            {
                const int start = e.step * ticksPerStep;
                const int len = std::max (e.end * ticksPerStep - start - 4, ticksPerStep / 2);   // kleine Lücke, damit Anschläge getrennt bleiben
                for (int p : e.pitches) idea.chordNotes.push_back ({ start, len, p, e.vel, false });
            }
            std::sort (idea.chordNotes.begin(), idea.chordNotes.end(), [] (const Note& a, const Note& b) { return a.start != b.start ? a.start < b.start : a.pitch < b.pitch; });
        }

        // Bass: Akkordgrundtöne, Muster und Slides (Bass-Seed)
        void buildBass (Idea& idea, const StyleProfile& st)
        {
            Rng rng (mixSeed (idea.key.bass, 0xBA, static_cast<std::uint64_t> (idea.settings.style)));
            std::vector<int> w;
            for (const auto& p : st.bassPatterns) w.push_back (p.weight);
            const auto& pat = st.bassPatterns[static_cast<size_t> (std::max (0, rng.weighted (w)))].steps;
            const int steps = idea.bars * stepsPerBar;
            int prevPitch = (st.bassLow + st.bassHigh) / 2;
            int prevChord = -1;
            for (int sIdx = 0; sIdx < steps; ++sIdx)
            {
                const int tick = sIdx * ticksPerStep;
                const Chord* c = chordAt (idea, tick);
                const int ci = static_cast<int> (c - idea.chords.data());
                const bool change = ci != prevChord;
                prevChord = ci;
                const char ch = pat[static_cast<size_t> (sIdx % stepsPerBar)];
                const bool hit = ch == 'x' || change;
                if (hit)
                {
                    // Grundton in die Lage, die dem vorigen Ton am nächsten ist
                    int best = -1;
                    for (int p = st.bassLow; p <= st.bassHigh; ++p)
                        if (pitchClass (p) == c->rootPc && (best < 0 || std::abs (p - prevPitch) < std::abs (best - prevPitch))) best = p;
                    if (best < 0) best = st.bassLow + pitchClass (c->rootPc - st.bassLow);
                    if (! idea.bass.empty() && idea.bass.back().start + idea.bass.back().length > tick)
                        idea.bass.back().length = tick - idea.bass.back().start;
                    idea.bass.push_back ({ tick, ticksPerStep, best, sIdx % stepsPerBar == 0 ? 110 : 100, false });
                    prevPitch = best;
                }
                else if (ch == '-' && ! idea.bass.empty())
                {
                    auto& b = idea.bass.back();
                    if (b.start + b.length == tick) b.length += ticksPerStep;
                }
            }
            // Slides: gebundener Übergang zu einem anderen Ton
            for (size_t k = 0; k + 1 < idea.bass.size(); ++k)
            {
                auto& a = idea.bass[k];
                const auto& b = idea.bass[k + 1];
                if (a.start + a.length >= b.start - 2 && a.pitch != b.pitch && rng.chance (st.bassSlide)) a.slide = true;
            }
        }

        // --------------------------------------------------------------------------------------------------------
        // Melodie
        // --------------------------------------------------------------------------------------------------------
        struct MelCtx
        {
            const Idea* idea = nullptr;
            const MelodyRules* rules = nullptr;
            std::vector<int> steps;
            int base = 60, lo = 60, hi = 84, degLo = 0, degHi = 14;
            std::vector<int> stablePcs;

            int n() const noexcept { return static_cast<int> (steps.size()); }
            int rawPitch (int deg) const noexcept
            {
                const int oct = deg >= 0 ? deg / n() : -((-deg + n() - 1) / n());
                return base + 12 * oct + steps[static_cast<size_t> (deg - oct * n())];
            }
            // mit Leitton, wenn der Akkord ihn verlangt (Dur-Dominante in Moll)
            int pitch (int deg, int tick) const noexcept
            {
                int p = rawPitch (deg);
                const Chord* c = chordAt (*idea, tick);
                if (c != nullptr && ! hasPc (c->tones, p) && hasPc (c->tones, p + 1) && ! inScale (p + 1, idea->settings.root, idea->settings.scale)) ++p;
                return p;
            }
            bool chordTone (int deg, int tick) const noexcept
            {
                const Chord* c = chordAt (*idea, tick);
                return c != nullptr && hasPc (c->tones, pitch (deg, tick));
            }
            // nächster Akkordton (Stufe), bevorzugt in Bewegungsrichtung
            int nearestChordDeg (int deg, int tick, int dir) const noexcept
            {
                if (chordTone (deg, tick)) return deg;
                for (int d = 1; d <= 3; ++d)
                {
                    const int a = deg + (dir >= 0 ? d : -d), b = deg - (dir >= 0 ? d : -d);
                    if (a >= degLo && a <= degHi && chordTone (a, tick)) return a;
                    if (b >= degLo && b <= degHi && chordTone (b, tick)) return b;
                }
                return deg;
            }
            int clampDeg (int deg) const noexcept { return clampInt (deg, degLo, degHi); }

            // Akkordton auf der Zählzeit, aber ohne die Sprunggrenze zu reißen (Pentatonik hat große Stufen):
            // erst der nächste Akkordton, dann andere Akkordtöne in Reichweite, sonst der Ton selbst
            int snapWithin (int deg, int tick, int dir, int prevPitch) const noexcept
            {
                const int limit = rules->maxLeap;
                const int a = nearestChordDeg (deg, tick, dir);
                if (prevPitch < 0 || std::abs (pitch (a, tick) - prevPitch) <= limit) return a;
                int best = -999, bestDist = 999;
                for (int d = deg - 4; d <= deg + 4; ++d)
                {
                    if (d < degLo || d > degHi || ! chordTone (d, tick)) continue;
                    const int jump = std::abs (pitch (d, tick) - prevPitch);
                    if (jump <= limit && std::abs (d - deg) < bestDist) { bestDist = std::abs (d - deg); best = d; }
                }
                if (best != -999) return best;
                return std::abs (pitch (deg, tick) - prevPitch) <= limit ? deg : a;
            }
        };

        struct RNote { int start, length; bool ornament; };

        // Rhythmus eines Motivs (Schritte relativ zum Motivanfang)
        std::vector<RNote> motifRhythm (Rng& rng, int motifBars, int count, const MelodyRules& m, int restTarget)
        {
            const int stepsTotal = motifBars * stepsPerBar;
            std::vector<int> w (static_cast<size_t> (stepsTotal), 0);
            for (int sIdx = 0; sIdx < stepsTotal; ++sIdx)
            {
                const int inBar = sIdx % stepsPerBar;
                int x = (inBar % 4 == 0) ? 30 : ((inBar % 2 == 0) ? 8 + m.syncopation / 2 : 2 + m.syncopation / 4);
                if (inBar == 0) x += 12;
                if (sIdx >= stepsTotal - 3) x /= 3;                // Luft am Motivende
                w[static_cast<size_t> (sIdx)] = x;
            }
            std::vector<int> on;
            count = clampInt (count, 3, 7);
            while (static_cast<int> (on.size()) < count)
            {
                const int k = rng.weighted (w);
                if (k < 0) break;
                on.push_back (k);
                w[static_cast<size_t> (k)] = 0;
                // direkte Nachbarn seltener (keine Klumpen aus Sechzehnteln)
                if (k > 0) w[static_cast<size_t> (k - 1)] /= 3;
                if (k + 1 < stepsTotal) w[static_cast<size_t> (k + 1)] /= 3;
            }
            std::sort (on.begin(), on.end());
            if (! on.empty() && on.front() > 6) on.front() = (on.front() % 2 == 0) ? 2 : 0;
            std::sort (on.begin(), on.end());
            on.erase (std::unique (on.begin(), on.end()), on.end());

            std::vector<RNote> notes;
            for (size_t k = 0; k < on.size(); ++k)
            {
                const int next = k + 1 < on.size() ? on[k + 1] : stepsTotal;
                const int gap = next - on[k];
                int len = gap;
                if (! rng.chance (m.longNotes)) len = std::min (gap, rng.range (1, 3));
                notes.push_back ({ on[k], std::max (1, len), false });
            }
            // Pausenanteil Richtung Ziel schieben
            auto restPct = [&]
            {
                int sound = 0;
                for (const auto& nn : notes) sound += nn.length;
                return 100 - sound * 100 / stepsTotal;
            };
            for (int guard = 0; guard < 12; ++guard)
            {
                const int r = restPct();
                if (r > restTarget + 8)
                {
                    // eine kurze Note bis zum nächsten Einsatz verlängern
                    for (size_t k = 0; k < notes.size(); ++k)
                    {
                        const int next = k + 1 < notes.size() ? notes[k + 1].start : stepsTotal - 1;
                        if (notes[k].length < next - notes[k].start) { notes[k].length = next - notes[k].start; break; }
                    }
                }
                else if (r < restTarget - 8)
                {
                    // die längste Note kürzen
                    size_t best = 0;
                    for (size_t k = 1; k < notes.size(); ++k) if (notes[k].length > notes[best].length) best = k;
                    if (notes[best].length <= 2) break;
                    notes[best].length = std::max (2, notes[best].length / 2);
                }
                else break;
            }
            for (auto& nn : notes) { nn.start *= ticksPerStep; nn.length *= ticksPerStep; }
            return notes;
        }

        // Abwandlung: ein Einsatz rückt um eine Sechzehntel, ein Ton fällt weg oder kommt dazu
        std::vector<RNote> varyRhythm (Rng& rng, std::vector<RNote> r, int motifTicks)
        {
            if (r.size() >= 2 && rng.chance (60))
            {
                const size_t k = static_cast<size_t> (rng.range (1, static_cast<int> (r.size()) - 1));
                const int shift = rng.chance (50) ? ticksPerStep : -ticksPerStep;
                const int ns = r[k].start + shift;
                const int prevEnd = r[k - 1].start + ticksPerStep;
                const int nextStart = k + 1 < r.size() ? r[k + 1].start : motifTicks;
                if (ns >= prevEnd && ns + ticksPerStep <= nextStart)
                {
                    r[k].length = std::max (ticksPerStep, std::min (r[k].length - shift, nextStart - ns));
                    r[k].start = ns;
                    r[k - 1].length = std::min (r[k - 1].length, ns - r[k - 1].start);
                }
            }
            if (rng.chance (30))
            {
                if (r.size() > 3 && rng.chance (50)) r.pop_back();
                else if (r.size() < 7)
                {
                    // einen Ton in die größte Lücke der zweiten Hälfte setzen
                    for (size_t k = r.size() / 2; k < r.size(); ++k)
                    {
                        const int next = k + 1 < r.size() ? r[k + 1].start : motifTicks;
                        const int end = r[k].start + r[k].length;
                        if (next - r[k].start >= 4 * ticksPerStep && end - r[k].start >= 2 * ticksPerStep)
                        {
                            const int mid = r[k].start + ((next - r[k].start) / (2 * ticksPerStep)) * ticksPerStep;
                            r[k].length = mid - r[k].start;
                            r.insert (r.begin() + static_cast<long> (k) + 1, RNote { mid, std::min (2 * ticksPerStep, next - mid), false });
                            break;
                        }
                    }
                }
            }
            return r;
        }

        struct Plan { int motifBars = 1; std::vector<Phrase> phrases; std::vector<std::vector<RNote>> rhythms; };

        Plan planRhythm (const Idea& idea, const StyleProfile& st, int restTarget)
        {
            Plan plan;
            const auto& m = st.melody;
            Rng rng (mixSeed (idea.key.rhythm, 0x3E, static_cast<std::uint64_t> (idea.settings.style)));
            const std::array<int, 2> mw { m.motifBars[0], idea.bars >= 4 ? m.motifBars[1] : 0 };
            plan.motifBars = rng.weighted (mw) == 1 ? 2 : 1;
            const int M = plan.motifBars;
            const int motifTicks = M * ticksPerBar;

            const int d = clampInt (idea.settings.density + 0, 0, 100);
            const int perBar = m.notesMin * 100 + (m.notesMax - m.notesMin) * d;          // x100
            const int count = clampInt ((perBar * M + 50) / 100 + rng.range (-1, 1), 3, 7);

            std::string roles;
            const int phrasesN = idea.bars / M;
            if (M == 1) roles = idea.bars == 2 ? "AC" : (idea.bars == 4 ? "AVBC" : "AVBWAVDC");
            else        roles = idea.bars == 4 ? "AC" : "AVBC";
            roles = roles.substr (0, static_cast<size_t> (phrasesN));

            const auto rA = motifRhythm (rng, M, count, m, restTarget);
            const auto rB = motifRhythm (rng, M, clampInt (count + rng.range (-1, 1), 3, 7), m, restTarget);
            for (int k = 0; k < phrasesN; ++k)
            {
                const char role = roles[static_cast<size_t> (k)];
                std::vector<RNote> r;
                switch (role)
                {
                    case 'A': r = rA; break;
                    case 'V': case 'W': r = varyRhythm (rng, rA, motifTicks); break;
                    case 'B': r = rB; break;
                    case 'D': r = varyRhythm (rng, rB, motifTicks); break;
                    default:  // Schlusswendung: Motiv-Rhythmus, letzter Ton lang
                    {
                        r = rA;
                        if (r.size() > 3 && r.back().start > motifTicks - 3 * ticksPerStep) r.pop_back();
                        r.back().length = std::max (r.back().length, motifTicks - r.back().start - ticksPerStep);
                        break;
                    }
                }
                // Triolen-Verzierung (Trap/Drill): ein Achtel wird zu drei Sechzehntel-Triolen
                if (rng.chance (m.triplets) && role != 'C')
                {
                    for (size_t i = 0; i < r.size(); ++i)
                    {
                        if (r[i].start % (2 * ticksPerStep) == 0 && r[i].length >= 2 * ticksPerStep && i > 0)
                        {
                            const RNote a { r[i].start, 16, true }, b { r[i].start + 16, 16, true }, c { r[i].start + 32, r[i].length - 32, true };
                            r[i] = a;
                            r.insert (r.begin() + static_cast<long> (i) + 1, { b, c });
                            break;
                        }
                    }
                }
                Phrase ph { k * motifTicks, motifTicks, role == 'W' ? 'V' : (role == 'D' ? 'B' : role) };
                plan.phrases.push_back (ph);
                plan.rhythms.push_back (r);
            }
            return plan;
        }

        // Tonhöhen einer Phrase von Grund auf (Motiv A oder Antwort B)
        std::vector<int> freshContour (Rng& rng, const MelCtx& mc, const std::vector<RNote>& r, int offset, int startDeg, int descend, int centrePitch)
        {
            std::vector<int> degs;
            int deg = startDeg, lastMove = 0, same = 0;
            for (size_t k = 0; k < r.size(); ++k)
            {
                const int tick = offset + r[k].start;
                if (k > 0)
                {
                    int move = 0;
                    if (r[k].ornament && r[k - 1].ornament) move = -lastMove;                     // Triole: Wechselnote zurück
                    else if (std::abs (lastMove) >= 3) move = -sgn (lastMove);                     // Sprung wird zurückgeführt
                    else
                    {
                        const int kind = rng.weighted ({ 58, 24, same >= 1 ? 0 : 8, mc.rules->leapChance });
                        const int size = kind == 0 ? 1 : (kind == 1 ? 2 : (kind == 2 ? 0 : rng.range (3, 4)));
                        const int dir = rng.chance (descend) ? -1 : 1;
                        move = dir * size;
                    }
                    int nd = deg + move;
                    if (nd < mc.degLo || nd > mc.degHi) nd = deg - move;                         // am Rand umkehren
                    // Sprunggrenze des Stils in Halbtönen
                    if (std::abs (mc.rawPitch (nd) - mc.rawPitch (deg)) > mc.rules->maxLeap) nd = deg + sgn (move);
                    lastMove = nd - deg;
                    same = nd == deg ? same + 1 : 0;
                    deg = mc.clampDeg (nd);
                }
                // um die Mitte bleiben: mehr als 9 Halbtöne weg -> zurück Richtung Mitte
                if (k > 0 && std::abs (mc.rawPitch (deg) - centrePitch) > 9)
                {
                    const int back = deg + (mc.rawPitch (deg) > centrePitch ? -1 : 1) * 2;
                    lastMove = back - deg + lastMove;
                    deg = mc.clampDeg (back);
                }
                const int prevPitch = k > 0 ? mc.pitch (degs.back(), offset + r[k - 1].start) : -1;
                if (onBeat (tick)) deg = mc.snapWithin (deg, tick, lastMove, prevPitch);
                degs.push_back (deg);
            }
            return degs;
        }

        int stableDegNear (const MelCtx& mc, int deg, int tick)
        {
            int best = deg, bestCost = 1 << 20;
            for (int d = deg - 4; d <= deg + 4; ++d)
            {
                if (d < mc.degLo || d > mc.degHi) continue;
                const int p = mc.pitch (d, tick);
                if (! hasPc (mc.stablePcs, p)) continue;
                int cost = std::abs (d - deg) * 10;
                if (! mc.chordTone (d, tick)) cost += 15;
                if (cost < bestCost) { bestCost = cost; best = d; }
            }
            return best;
        }

        std::vector<Note> buildMelody (Rng& rng, const MelCtx& mc, const Plan& plan, const StyleProfile& st)
        {
            std::vector<std::vector<int>> degs (plan.phrases.size());
            const int centre = (mc.degLo + mc.degHi) / 2;
            const int descend = st.melody.descend;
            int netA = 0;
            for (size_t k = 0; k < plan.phrases.size(); ++k)
            {
                const auto& ph = plan.phrases[k];
                const auto& r = plan.rhythms[k];
                const int off = ph.start;
                std::vector<int> d;
                if (ph.role == 'A' && k > 0 && ! degs[0].empty() && plan.rhythms[0].size() == r.size())
                    d = degs[0];                                                      // Motiv kehrt wieder
                else if (ph.role == 'A' || (k == 0))
                {
                    const int start = mc.nearestChordDeg (centre + rng.range (-2, 2), off, 0);
                    d = freshContour (rng, mc, r, off, start, descend, mc.rawPitch (centre));
                    netA = d.back() - d.front();
                }
                else if (ph.role == 'B')
                {
                    // Antwort: setzt an, wo die vorige Phrase endete, Gesamtrichtung entgegen dem Motiv
                    const int prevEnd = degs[k - 1].empty() ? centre : degs[k - 1].back();
                    const int desc = netA > 0 ? std::min (90, descend + 25) : (netA < 0 ? std::max (10, descend - 25) : descend);
                    d = freshContour (rng, mc, r, off, mc.clampDeg (prevEnd + rng.range (-1, 1)), desc, mc.rawPitch (centre));
                }
                else
                {
                    // Abwandlung / Schluss: Motiv-Kontur, versetzt in der Skala, Akkordtöne auf den Zählzeiten
                    const auto& src = degs[0];
                    int shift = ph.role == 'C' ? 0 : std::vector<int> { 0, 1, -1, 2, -2 }[static_cast<size_t> (rng.weighted ({ 25, 20, 25, 12, 18 }))];
                    // Versetzung nur, wenn das Motiv damit um die Mitte bleibt (höchstens 9 Halbtöne weg)
                    for (int si : src)
                        if (std::abs (mc.rawPitch (mc.clampDeg (si + shift)) - mc.rawPitch (centre)) > 9) { shift = 0; break; }
                    for (size_t i = 0; i < r.size(); ++i)
                    {
                        const size_t si = std::min (i, src.size() - 1);
                        int nd = mc.clampDeg (src[si] + shift);
                        const int prevP = d.empty() ? (k > 0 && ! degs[k - 1].empty() ? mc.pitch (degs[k - 1].back(), off) : -1)
                                                    : mc.pitch (d.back(), off + r[i - 1].start);
                        if (onBeat (off + r[i].start)) nd = mc.snapWithin (nd, off + r[i].start, 0, prevP);
                        d.push_back (nd);
                    }
                    // anderer Schluss (nicht bei der Schlusswendung, die bekommt unten ihren stabilen Ton)
                    if (ph.role == 'V' && d.size() >= 2)
                    {
                        const size_t last = d.size() - 1;
                        int nd = d[last - 1] + (rng.chance (descend) ? -1 : 1) * rng.range (1, 2);
                        nd = mc.clampDeg (nd);
                        if (nd == d[last]) nd = mc.clampDeg (nd + (nd > centre ? -1 : 1));
                        if (onBeat (off + r[last].start)) nd = mc.snapWithin (nd, off + r[last].start, 0, mc.pitch (d[last - 1], off + r[last - 1].start));
                        d[last] = nd;
                    }
                }
                degs[k] = d;
            }
            // Schlusston: stabil (Grundton, Terz, Quinte der Tonart), möglichst auch Akkordton
            if (! degs.empty() && ! degs.back().empty())
            {
                const auto& lastR = plan.rhythms.back();
                const int tick = plan.phrases.back().start + lastR.back().start;
                degs.back().back() = stableDegNear (mc, degs.back().back(), tick);
            }

            // Tonwiederholungen begrenzen (höchstens 2 gleiche hintereinander)
            std::vector<Note> out;
            int run = 0, prevPitch = -1;
            for (size_t k = 0; k < plan.phrases.size(); ++k)
            {
                const auto& r = plan.rhythms[k];
                for (size_t i = 0; i < r.size(); ++i)
                {
                    const int tick = plan.phrases[k].start + r[i].start;
                    int deg = degs[k][i];
                    int p = mc.pitch (deg, tick);
                    const bool lastNote = k + 1 == plan.phrases.size() && i + 1 == r.size();
                    if (p == prevPitch && run >= 2 && ! lastNote)
                    {
                        deg = mc.clampDeg (deg + (deg > (mc.degLo + mc.degHi) / 2 ? -1 : 1));
                        p = mc.pitch (deg, tick);
                    }
                    run = p == prevPitch ? run + 1 : 1;
                    prevPitch = p;
                    const int vel = r[i].ornament ? 78 : (tick % (2 * ticksPerQuarter) == 0 ? 100 : (onBeat (tick) ? 94 : 86));
                    out.push_back ({ tick, std::max (12, r[i].length - 6), p, vel, false });
                }
            }
            return out;
        }
    }

    // ------------------------------------------------------------------------------------------------------------
    // Kennzahlen und Bewertung
    // ------------------------------------------------------------------------------------------------------------
    MelodyStats melodyStats (const Idea& idea, const Profiles& pr)
    {
        MelodyStats s;
        const auto& mel = idea.melody;
        s.notes = static_cast<int> (mel.size());
        s.restTargetPct = idea.restTargetPct;
        if (mel.empty()) return s;
        const auto& st = pr.styles[static_cast<size_t> (clampInt (idea.settings.style, 0, static_cast<int> (pr.styles.size()) - 1))];
        const int root = idea.settings.root;

        int inScaleN = 0, strongCt = 0, steps = 0, sameTr = 0, offbeats = 0;
        int lo = 999, hi = -999;
        std::vector<int> lengths;
        for (size_t k = 0; k < mel.size(); ++k)
        {
            const auto& n = mel[k];
            const Chord* c = chordAt (idea, n.start);
            const bool ct = c != nullptr && hasPc (c->tones, n.pitch);
            if (inScale (n.pitch, root, idea.settings.scale) || ct) ++inScaleN;
            if (onBeat (n.start)) { ++s.strongNotes; if (ct) ++strongCt; }
            else ++offbeats;
            if (n.length < 24 && n.start % 16 == 0 && n.start % 24 != 0) ++s.triplets;
            lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch);
            if (std::find (lengths.begin(), lengths.end(), n.length) == lengths.end()) lengths.push_back (n.length);
            if (k > 0)
            {
                const int iv = n.pitch - mel[k - 1].pitch;
                const int a = std::abs (iv);
                s.maxLeap = std::max (s.maxLeap, a);
                if (a > st.melody.maxLeap) ++s.leapsOverLimit;
                if (a <= 4) ++steps;
                if (iv == 0) ++sameTr;
                if (k + 1 < mel.size() && a >= 5)
                {
                    const int next = mel[k + 1].pitch - n.pitch;
                    if (sgn (next) == sgn (iv) && next != 0) ++s.unrecoveredLeaps;
                }
            }
        }
        const int trans = std::max (1, s.notes - 1);
        s.inScalePct = inScaleN * 100 / s.notes;
        s.chordToneStrongPct = s.strongNotes > 0 ? strongCt * 100 / s.strongNotes : 100;
        s.range = hi - lo;
        s.stepwisePct = steps * 100 / trans;
        s.sameTransitionsPct = sameTr * 100 / trans;
        s.distinctLengths = static_cast<int> (lengths.size());
        s.offbeatPct = offbeats * 100 / s.notes;

        // längste Folge gleicher Töne, Zickzack und Einbahn-Läufe
        int run = 1, zig = 0, mono = 0, prevDir = 0;
        for (size_t k = 1; k < mel.size(); ++k)
        {
            run = mel[k].pitch == mel[k - 1].pitch ? run + 1 : 1;
            s.maxSameRun = std::max (s.maxSameRun, run);
            const int dir = sgn (mel[k].pitch - mel[k - 1].pitch);
            if (dir != 0 && prevDir != 0)
            {
                if (dir != prevDir) { ++zig; mono = 0; if (zig == 6) ++s.zigzagRuns; }
                else { ++mono; zig = 0; if (mono == 5) ++s.monotoneRuns; }
            }
            if (dir != 0) prevDir = dir;
        }
        s.maxSameRun = std::max (s.maxSameRun, 1);

        // Pausenanteil: Zeit, in der keine Melodienote klingt
        std::vector<char> sounding (static_cast<size_t> (idea.totalTicks() / 8 + 1), 0);
        for (const auto& n : mel)
            for (int t = n.start / 8; t < std::min (static_cast<int> (sounding.size()), (n.start + n.length) / 8); ++t) sounding[static_cast<size_t> (t)] = 1;
        int on = 0;
        for (char c : sounding) on += c;
        s.restPct = 100 - on * 100 / static_cast<int> (sounding.size());

        // Schluss
        const int lastPc = pitchClass (mel.back().pitch - root);
        const bool major = idea.settings.scale == Scale::Major;
        s.stableEnd = lastPc == 0 || lastPc == 7 || lastPc == (major ? 4 : 3);
        s.leadingToneEnd = lastPc == 11;

        // Motiv-Wiederkehr: erste Phrase gegen spätere A/V/C-Phrasen (Rhythmus und Intervalle)
        int simSum = 0, simN = 0;
        if (idea.phrases.size() > 1)
        {
            auto notesIn = [&] (const Phrase& ph)
            {
                std::vector<Note> v;
                for (const auto& n : mel) if (n.start >= ph.start && n.start < ph.start + ph.length) v.push_back (n);
                return v;
            };
            const auto a = notesIn (idea.phrases[0]);
            for (size_t k = 1; k < idea.phrases.size(); ++k)
            {
                const auto& ph = idea.phrases[k];
                if (ph.role == 'B') continue;
                const auto b = notesIn (ph);
                if (a.empty() || b.empty()) continue;
                int rh = 0;
                for (const auto& x : a)
                    for (const auto& y : b) if (x.start - idea.phrases[0].start == y.start - ph.start) { ++rh; break; }
                int iv = 0, ivN = 0;
                for (size_t i = 1; i < std::min (a.size(), b.size()); ++i)
                {
                    ++ivN;
                    if (a[i].pitch - a[i - 1].pitch == b[i].pitch - b[i - 1].pitch) ++iv;
                }
                const int rSim = rh * 100 / static_cast<int> (std::max (a.size(), b.size()));
                const int iSim = ivN > 0 ? iv * 100 / ivN : 100;
                simSum += (rSim + iSim) / 2;
                ++simN;
            }
        }
        s.motifReturnPct = simN > 0 ? simSum / simN : 60;
        return s;
    }

    Score scoreMelody (const MelodyStats& m, const Profiles& pr)
    {
        Score sc;
        sc.chordToneStrong = m.chordToneStrongPct;
        sc.leaps = clampInt (100 - 25 * m.leapsOverLimit - 10 * m.unrecoveredLeaps - (m.maxLeap > 12 ? 50 : 0), 0, 100);
        // Wiederkehr: 50-85 % ideal; ganz gleich ist zu stur, ganz anders kein Motiv
        sc.repetition = m.motifReturnPct >= 50 && m.motifReturnPct <= 85 ? 100
                      : (m.motifReturnPct > 85 ? 100 - (m.motifReturnPct - 85) * 3 : clampInt (100 - (50 - m.motifReturnPct) * 2, 0, 100));
        sc.range = m.range <= 12 ? 100 : (m.range <= 14 ? 85 : (m.range <= 16 ? 60 : 30));
        sc.rests = clampInt (100 - 3 * std::abs (m.restPct - m.restTargetPct), 0, 100);
        sc.variety = clampInt ((m.distinctLengths >= 3 ? 100 : (m.distinctLengths == 2 ? 70 : 30)) - (m.offbeatPct == 0 ? 30 : 0), 0, 100);
        sc.ending = m.leadingToneEnd ? 0 : (m.stableEnd ? 100 : 40);
        sc.sameNote = clampInt ((m.maxSameRun <= 2 ? 100 : (m.maxSameRun == 3 ? 60 : 20)) - std::max (0, m.sameTransitionsPct - 25) * 2, 0, 100);
        sc.stepwise = clampInt (m.stepwisePct * 100 / 75, 0, 100);
        sc.contour = clampInt (100 - 20 * (m.zigzagRuns + m.monotoneRuns), 0, 100);
        const auto& w = pr.score;
        const int sum = w.chordToneStrong + w.leaps + w.repetition + w.range + w.rests + w.variety + w.ending + w.sameNote + w.stepwise + w.contour;
        const int acc = sc.chordToneStrong * w.chordToneStrong + sc.leaps * w.leaps + sc.repetition * w.repetition + sc.range * w.range
                      + sc.rests * w.rests + sc.variety * w.variety + sc.ending * w.ending + sc.sameNote * w.sameNote + sc.stepwise * w.stepwise
                      + sc.contour * w.contour;
        sc.total = sum > 0 ? acc / sum : 0;
        return sc;
    }

    ChordStats chordStats (const Idea& idea, const Profiles& pr)
    {
        ChordStats cs;
        const auto& st = pr.styles[static_cast<size_t> (clampInt (idea.settings.style, 0, static_cast<int> (pr.styles.size()) - 1))];
        const auto& mood = pr.moods[static_cast<size_t> (idea.settings.mood)];
        const int lo = st.chordLow + mood.registerShift, hi = st.chordHigh + mood.registerShift;
        int moveSum = 0, voices = 0;
        for (size_t k = 0; k < idea.chords.size(); ++k)
        {
            const auto& c = idea.chords[k];
            for (int p : c.voicing) if (p < lo || p > hi) cs.inRegister = false;
            std::vector<int> pcs;
            for (int p : c.voicing) if (! hasPc (pcs, p)) pcs.push_back (pitchClass (p));
            if (pcs.size() != c.tones.size()) cs.tonesCorrect = false;
            for (int t : c.tones) if (! hasPc (pcs, t)) cs.tonesCorrect = false;
            if (k > 0 && idea.chords[k - 1].voicing != c.voicing)
            {
                const int mv = voiceMovement (idea.chords[k - 1].voicing, c.voicing);
                moveSum += mv;
                voices += static_cast<int> (c.voicing.size());
                cs.maxMove = std::max (cs.maxMove, mv);
                ++cs.changes;
            }
        }
        cs.avgMovePerVoiceX10 = voices > 0 ? moveSum * 10 / voices : 0;
        return cs;
    }

    // ------------------------------------------------------------------------------------------------------------
    Idea generate (const Settings& settingsIn, const Key& key, const Profiles& pr)
    {
        Idea idea;
        idea.settings = settingsIn;
        auto& s = idea.settings;
        s.root = clampInt (s.root, 0, 11);
        s.style = clampInt (s.style, 0, static_cast<int> (pr.styles.size()) - 1);
        s.bars = s.bars <= 2 ? 2 : (s.bars <= 4 ? 4 : 8);
        s.density = clampInt (s.density, 0, 100);
        idea.key = key;
        idea.bars = s.bars;
        idea.effectiveScale = effectiveScale (s.scale, s.mood);
        const auto& st = pr.styles[static_cast<size_t> (s.style)];
        const auto& mood = pr.moods[static_cast<size_t> (s.mood)];
        idea.bpm = st.bpm;

        buildChords (idea, st, mood);
        buildComp (idea, st);
        buildBass (idea, st);

        // Melodie: Rhythmus fest (Rhythmus-Seed), dann bis zu N Tonhöhen-Kandidaten (Melodie-Seed), der beste gewinnt
        const int density = clampInt (s.density + mood.densityShift, 0, 100);
        idea.restTargetPct = st.melody.restMax - (st.melody.restMax - st.melody.restMin) * density / 100;
        Settings dens = s;
        dens.density = density;
        Idea forPlan = idea;
        forPlan.settings = dens;
        const Plan plan = planRhythm (forPlan, st, idea.restTargetPct);
        idea.phrases = plan.phrases;

        MelCtx mc;
        mc.idea = &idea;
        mc.rules = &st.melody;
        mc.steps = scaleSteps (s.scale);
        mc.lo = st.melody.lowestNote + mood.registerShift;
        mc.hi = st.melody.highestNote + mood.registerShift;
        mc.base = 60 + s.root;
        mc.degLo = -30; mc.degHi = 30;
        while (mc.rawPitch (mc.degLo) < mc.lo) ++mc.degLo;
        while (mc.rawPitch (mc.degHi) > mc.hi) --mc.degHi;
        // stabile Töne der Tonart: Grundton, Terz, Quinte
        mc.stablePcs = { pitchClass (s.root), pitchClass (s.root + (s.scale == Scale::Major ? 4 : 3)), pitchClass (s.root + 7) };

        const int candidates = clampInt (pr.candidates, 1, 64);
        int bestTotal = -1;
        for (int k = 0; k < candidates; ++k)
        {
            Rng rng (mixSeed (key.melody, 0x3E10 + static_cast<std::uint64_t> (s.style), static_cast<std::uint64_t> (k)));
            Idea cand = idea;
            cand.melody = buildMelody (rng, mc, plan, st);
            const auto stats = melodyStats (cand, pr);
            const auto sc = scoreMelody (stats, pr);
            if (sc.total > bestTotal)
            {
                bestTotal = sc.total;
                idea.melody = cand.melody;
                idea.score = sc;
            }
        }
        idea.candidates = candidates;
        return idea;
    }
}
