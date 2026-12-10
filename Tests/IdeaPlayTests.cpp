#include "TestUtil.h"
#include "idea/IdeaSequencer.h"
#include "idea/IdeaSession.h"
#include "idea/IdeaMidi.h"

using namespace ayx;
using namespace ayx::idea;

// IDEA, Schritte 3–6: Sequencer (probengenau, Host-Takt, Loops, Sprünge, keine hängenden Töne), Sitzung (Seeds, Sperren,
// Verlauf, Favoriten, Zustand), MIDI-Export (Format 1, Rundreise), Vorschau im Prozessor (eigene Stimmen).
namespace test
{
    namespace
    {
        struct PlayHead final : juce::AudioPlayHead
        {
            double bpm = 120.0, ppq = 0.0;
            bool playing = true;
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo pi;
                pi.setBpm (bpm);
                pi.setIsPlaying (playing);
                pi.setPpqPosition (ppq);
                return pi;
            }
        };

        struct SeqEvent
        {
            long long sample = 0;
            int track = 0, pitch = 0;
            bool on = false;
            bool operator== (const SeqEvent&) const = default;
        };

        // Probe-Muster: 1 Takt (384 Ticks). Akkord über den ganzen Takt, drei Melodietöne, Bass mit Slide-Überlappung.
        void fillPattern (PlayPattern& p, int transpose = 0)
        {
            std::vector<PlayNote> v;
            for (int n : { 60, 64, 67 }) v.push_back ({ 0, 384, 0, static_cast<std::uint8_t> (n + transpose), 80 });
            v.push_back ({ 0, 48, 1, static_cast<std::uint8_t> (72 + transpose), 90 });
            v.push_back ({ 96, 144, 1, static_cast<std::uint8_t> (74 + transpose), 90 });
            v.push_back ({ 192, 240, 1, static_cast<std::uint8_t> (76 + transpose), 90 });
            v.push_back ({ 0, 200, 2, static_cast<std::uint8_t> (36 + transpose), 100 });
            v.push_back ({ 190, 384, 2, static_cast<std::uint8_t> (38 + transpose), 100 });
            std::stable_sort (v.begin(), v.end(), [] (const PlayNote& a, const PlayNote& b) { return a.start < b.start; });
            p.count = static_cast<int> (v.size());
            for (size_t i = 0; i < v.size(); ++i) p.notes[i] = v[i];
            p.length = 384;
        }

        struct SeqRig
        {
            IdeaSequencer seq;
            std::array<juce::MidiBuffer, 3> bufs;
            std::vector<SeqEvent> events;
            long long now = 0;

            SeqRig() { seq.prepare(); }

            void block (const Transport& t, int n)
            {
                std::array<juce::MidiBuffer*, 3> outs { &bufs[0], &bufs[1], &bufs[2] };
                for (auto* b : outs) b->clear();
                seq.process (t, n, outs);
                for (int tr = 0; tr < 3; ++tr)
                    for (const auto m : bufs[static_cast<size_t> (tr)])
                    {
                        const auto msg = m.getMessage();
                        if (msg.isNoteOn()) events.push_back ({ now + m.samplePosition, tr, msg.getNoteNumber(), true });
                        else if (msg.isNoteOff()) events.push_back ({ now + m.samplePosition, tr, msg.getNoteNumber(), false });
                    }
                now += n;
            }

            void run (const Transport& t, long long samples, const std::vector<int>& sizes)
            {
                size_t i = 0;
                const long long end = now + samples;
                while (now < end)
                {
                    const int n = static_cast<int> (std::min<long long> (sizes[i++ % sizes.size()], end - now));
                    block (t, n);
                }
            }

            // jede Taste je Spur: an/aus wechseln sich ab, nie zweimal an, am Ende alles aus
            bool balanced (juce::String* why = nullptr) const
            {
                std::map<std::pair<int, int>, int> state;
                for (const auto& e : events)
                {
                    auto& s = state[{ e.track, e.pitch }];
                    if (e.on) { if (s != 0) { if (why) *why = "doppelt an " + juce::String (e.pitch) + " @" + juce::String (e.sample); return false; } s = 1; }
                    else { if (s != 1) { if (why) *why = "aus ohne an " + juce::String (e.pitch) + " @" + juce::String (e.sample); return false; } s = 0; }
                }
                for (const auto& [k, v] : state) if (v != 0) { if (why) *why = "hängt: " + juce::String (k.second); return false; }
                return true;
            }

            int count (bool on) const { int c = 0; for (const auto& e : events) c += e.on == on ? 1 : 0; return c; }
        };
    }

    //==============================================================================
    static void sequencerTests (Ctx& ctx)
    {
        ctx.begin ("IDEA Sequencer: probengenau, Loops, Stopp");
        Transport free;
        free.sampleRate = 48000.0;
        free.bpm = 120.0;           // 1 Tick = 250 Proben, 1 Takt = 96000 Proben
        const long long spt = 250;

        {
            SeqRig r;
            fillPattern (r.seq.editPattern());
            r.seq.publishPattern();
            r.seq.setPlaying (true);
            r.run (free, 96000 * 2 + 48000, { 512 });
            bool exact = true;
            int ons = 0;
            for (const auto& e : r.events)
                if (e.on)
                {
                    ++ons;
                    // Erwartung: Start-Tick * 250 (je Zyklus + 96000)
                    const long long inBar = e.sample % 96000;
                    bool found = false;
                    for (long long st : { 0LL, 96LL, 190LL, 192LL })
                        if (inBar == st * spt) found = true;
                    exact = exact && found;
                }
            ctx.check (exact, "alle Einsätze genau auf der Probe (Tick x 250)");
            ctx.check (ons == 16 + 7, "2,5 Takte: " + juce::String (ons) + " Einsätze (erwartet 23)");
            // Loop-Grenze: Akkordtöne enden bei 96000 und beginnen dort neu (aus vor an)
            bool boundary = true;
            for (int pitch : { 60, 64, 67 })
            {
                int offIdx = -1, onIdx = -1;
                for (size_t i = 0; i < r.events.size(); ++i)
                {
                    const auto& e = r.events[i];
                    if (e.pitch == pitch && e.track == 0 && e.sample == 96000) (e.on ? onIdx : offIdx) = static_cast<int> (i);
                }
                boundary = boundary && offIdx >= 0 && onIdx > offIdx;
            }
            ctx.check (boundary, "Loop-Grenze: Akkord endet und beginnt auf derselben Probe, erst aus, dann an");
            // Bass-Slide: 38 beginnt vor dem Ende von 36 (Legato -> Glide)
            long long on38 = -1, off36 = -1;
            for (const auto& e : r.events)
            {
                if (e.track == 2 && e.pitch == 38 && e.on && on38 < 0) on38 = e.sample;
                if (e.track == 2 && e.pitch == 36 && ! e.on && off36 < 0) off36 = e.sample;
            }
            ctx.check (on38 == 190 * spt && off36 == 200 * spt, "Bass-Slide überlappt (an " + juce::String (on38) + ", aus " + juce::String (off36) + ")");

            // Stopp mitten im Takt: alles aus, nichts hängt
            r.seq.setPlaying (false);
            r.block (free, 512);
            juce::String why;
            ctx.check (r.balanced (&why), "Stopp: keine hängenden Töne " + why);
            ctx.check (r.seq.soundingCount() == 0 && ! r.seq.isRunning(), "Stopp: Sequencer leer und angehalten");
        }

        // Blockgröße egal
        {
            SeqRig a, b;
            for (auto* r : { &a, &b }) { fillPattern (r->seq.editPattern()); r->seq.publishPattern(); r->seq.setPlaying (true); }
            a.run (free, 96000 * 3, { 512 });
            b.run (free, 96000 * 3, { 37, 1000, 64, 333, 4096, 1, 129 });
            // Reihenfolge je Probe und Spur zählt (aus vor an), zwischen Spuren nicht
            for (auto* r : { &a, &b })
                std::stable_sort (r->events.begin(), r->events.end(), [] (const SeqEvent& x, const SeqEvent& y)
                                  { return x.sample != y.sample ? x.sample < y.sample : x.track < y.track; });
            ctx.check (a.events == b.events, "gleiche Ereignisse bei Blöcken 512 und 37/1000/64/333/4096/1/129 (" + juce::String (static_cast<int> (a.events.size())) + ")");
        }

        // Tempo: 140 BPM
        {
            SeqRig r;
            Transport t = free;
            t.bpm = 140.0;
            fillPattern (r.seq.editPattern());
            r.seq.publishPattern();
            r.seq.setPlaying (true);
            r.run (t, 120000, { 480 });
            const double tps = 140.0 * 96.0 / (60.0 * 48000.0);
            long long first = -1;
            for (const auto& e : r.events)
                if (e.on && e.track == 1 && e.pitch == 74 && first < 0) first = e.sample;
            const bool ok = first == static_cast<long long> (std::ceil (96.0 / tps));
            ctx.check (ok, "140 BPM: Melodieton auf Tick 96 an Probe " + juce::String (first));
        }

        // Loop aus: einmal spielen, dann Stopp
        {
            SeqRig r;
            fillPattern (r.seq.editPattern());
            r.seq.publishPattern();
            r.seq.setLoop (false);
            r.seq.setPlaying (true);
            r.run (free, 96000 * 2, { 512 });
            juce::String why;
            ctx.check (r.count (true) == 8 && r.balanced (&why), "Loop aus: genau ein Durchgang (" + juce::String (r.count (true)) + " Einsätze) " + why);
            ctx.check (! r.seq.isPlayRequested() && ! r.seq.isRunning(), "Loop aus: hält am Ende selbst an");
        }

        ctx.begin ("IDEA Sequencer: Host-Takt, Sprünge, neues Muster");
        {
            SeqRig r;
            fillPattern (r.seq.editPattern());
            r.seq.publishPattern();
            r.seq.setPlaying (true);
            Transport h = free;
            h.hostPlaying = true;
            h.ppq = 2.0;                    // Mitte des Takts (Tick 192)
            const int n = 480;
            const double qps = 120.0 / 60.0 / 48000.0;     // Viertel je Probe
            for (int i = 0; i < 100; ++i) { r.block (h, n); h.ppq += n * qps; }
            // Einstieg mitten im Takt: Akkord (0..384) und Bass 38 (190..384) werden sofort nachgeholt
            int chased = 0;
            for (const auto& e : r.events) if (e.on && e.sample == 0 && (e.track == 0 || (e.track == 2 && e.pitch == 38))) ++chased;
            ctx.check (chased == 4, "Start mitten im Takt: klingende Töne nachgeholt (" + juce::String (chased) + " von 4)");
            ctx.check (r.seq.isFollowingHost(), "folgt dem Host");
            const auto before = r.events.size();
            // Sprung (Klick in die Zeitleiste / Host-Loop): zurück auf Takt 1
            h.ppq = 0.0;
            r.block (h, n);
            bool offsFirst = false;
            for (size_t i = before; i < r.events.size(); ++i) if (! r.events[i].on) offsFirst = true;
            ctx.check (offsFirst, "Sprung: alte Töne sofort aus");
            for (int i = 0; i < 50; ++i) { h.ppq += n * qps; r.block (h, n); }
            // neues Muster während des Spiels (z. B. "Nur Melodie neu")
            fillPattern (r.seq.editPattern(), 2);
            r.seq.publishPattern();
            const auto swapAt = r.events.size();
            for (int i = 0; i < 300; ++i) { h.ppq += n * qps; r.block (h, n); }
            bool oldAfterSwap = false;
            for (size_t i = swapAt; i < r.events.size(); ++i)
                if (r.events[i].on && (r.events[i].pitch == 60 || r.events[i].pitch == 72)) oldAfterSwap = true;
            ctx.check (! oldAfterSwap, "neues Muster: danach nur noch die neuen Töne");
            // Host hält an -> Vorschau hält mit an
            h.hostPlaying = false;
            r.block (h, n);
            juce::String why;
            ctx.check (! r.seq.isRunning() && ! r.seq.isPlayRequested(), "Host-Stopp: Vorschau hält an");
            ctx.check (r.balanced (&why), "Host: keine hängenden Töne " + why);
        }

        // Zufallsfolge: Blöcke, Sprünge, Muster, Start/Stopp, Loop an/aus
        {
            SeqRig r;
            juce::Random rnd (77);
            Transport t = free;
            fillPattern (r.seq.editPattern());
            r.seq.publishPattern();
            double ppq = 0.0;
            for (int i = 0; i < 4000; ++i)
            {
                const int action = rnd.nextInt (100);
                if (action < 3) r.seq.setPlaying (! r.seq.isPlayRequested());
                else if (action < 5) { fillPattern (r.seq.editPattern(), rnd.nextInt (5)); r.seq.publishPattern(); }
                else if (action < 7) t.hostPlaying = ! t.hostPlaying;
                else if (action < 8) ppq = rnd.nextDouble() * 16.0;
                else if (action < 9) r.seq.setLoop (rnd.nextBool());
                else if (action < 10) t.bpm = 60.0 + rnd.nextInt (140);
                const int n = 1 + rnd.nextInt (2000);
                t.ppq = ppq;
                r.block (t, n);
                ppq += n * t.bpm / 60.0 / t.sampleRate;
            }
            r.seq.setPlaying (false);
            r.block (t, 64);
            juce::String why;
            ctx.check (r.balanced (&why) && r.seq.soundingCount() == 0, "4.000 Zufallsblöcke: an/aus stimmen, nichts hängt " + why);
        }
    }

    //==============================================================================
    static void sessionTests (Ctx& ctx)
    {
        ctx.begin ("IDEA Sitzung: Seeds, Sperren, Verlauf, Favoriten");
        const auto& prof = defaultProfiles();
        Settings st;
        st.root = 9; st.scale = Scale::NaturalMinor; st.style = 1; st.bars = 4; st.density = 50; st.mood = Mood::Dark;

        IdeaSession s;
        s.setRandomSeed (42);
        s.loadEntry (st, Key::single (4821));
        ctx.check (fingerprint (s.idea()) == fingerprint (generate (st, Key::single (4821), prof)), "Sitzung erzeugt dieselbe Idee wie der Kern");
        ctx.check (s.keyText() == "4821", "Seed sichtbar: " + s.keyText());

        // Sperren
        s.setLocked (Part::Chords, true);
        s.setLocked (Part::Bass, true);
        const Key k0 = s.key();
        s.newIdea();
        ctx.check (s.key().chords == k0.chords && s.key().bass == k0.bass && s.key().melody != k0.melody && s.key().rhythm != k0.rhythm,
                   "NEW IDEA: gesperrte Akkorde/Bass bleiben, Melodie/Rhythmus neu (" + s.keyText() + ")");
        s.setLocked (Part::Chords, false);
        s.setLocked (Part::Bass, false);

        // Nur Melodie neu: Akkorde und Bass bleiben gleich
        {
            const auto before = s.idea();
            s.renew (Part::Melody);
            ctx.check (s.idea().chordNotes == before.chordNotes && s.idea().bass == before.bass && s.idea().melody != before.melody,
                       "Nur Melodie neu: Akkorde und Bass unverändert");
            const auto b2 = s.idea();
            s.renew (Part::Bass);
            ctx.check (s.idea().chordNotes == b2.chordNotes && s.idea().melody == b2.melody, "Nur Bass neu: Akkorde und Melodie unverändert");
            const auto b3 = s.idea();
            s.renew (Part::Chords);
            ctx.check (s.key().melody == b3.key.melody && s.key().rhythm == b3.key.rhythm && s.idea().chords != b3.chords, "Nur Akkorde neu: andere Akkorde, gleiche Seeds sonst");
        }

        // Verlauf: 30, Favorit bleibt
        {
            IdeaSession h;
            h.setRandomSeed (7);
            h.toggleFavorite();
            const auto favKey = h.key();
            for (int i = 0; i < 40; ++i) h.newIdea();
            bool favKept = false;
            for (int i = 0; i < h.historySize(); ++i) favKept = favKept || (h.entry (i).favorite && h.entry (i).key == favKey);
            ctx.check (h.historySize() == IdeaSession::maxHistory, "Verlauf hält 30 Ideen (" + juce::String (h.historySize()) + ")");
            ctx.check (favKept, "Favorit bleibt im Verlauf");
            const auto now = fingerprint (h.idea());
            h.back();
            ctx.check (fingerprint (h.idea()) != now && h.canForward(), "Zurück: vorige Idee");
            h.forward();
            ctx.check (fingerprint (h.idea()) == now, "Vor: wieder dieselbe Idee");
            // Einstellung an einem Favoriten ändern -> neue Idee, der Favorit bleibt
            h.jumpTo (0);
            const auto favSettings = h.settings();
            auto other = favSettings;
            other.mood = Mood::Hype;
            const int size0 = h.historySize();
            h.setSettings (other);
            ctx.check (h.entry (0).settings == favSettings && h.historySize() == std::min (size0 + 1, 30) && h.settings().mood == Mood::Hype,
                       "Favorit ändern legt eine neue Idee an");
        }

        // Seed eintippen
        {
            IdeaSession e;
            ctx.check (! e.setKeyText ("abc") && ! e.setKeyText ("100000") && ! e.setKeyText (""), "ungültige Seeds abgelehnt");
            ctx.check (e.setKeyText ("4821.1033.4821.17") && e.key().melody == 1033 && e.key().bass == 17, "Seed mit vier Teilen");
            const auto fp = fingerprint (e.idea());
            IdeaSession f;
            f.setSettings (e.settings());
            f.setKeyText (e.keyText());
            ctx.check (fingerprint (f.idea()) == fp, "gleicher Seed + Einstellungen = gleiche Idee");
        }

        // Spuren: Oktave, Transponieren, Humanize, Slides
        {
            IdeaSession r;
            r.loadEntry (st, Key::single (31));
            const auto plain = r.renderTrack (TrackMelody);
            r.track (TrackMelody).octave = 1;
            r.track (TrackMelody).transpose = -2;
            const auto moved = r.renderTrack (TrackMelody);
            bool shift = plain.size() == moved.size();
            for (size_t i = 0; shift && i < plain.size(); ++i) shift = moved[i].pitch == plain[i].pitch + 10 && moved[i].start == plain[i].start;
            ctx.check (shift, "Oktave +1, Transponieren -2: alle Töne +10 Halbtöne");
            r.humanize = true;
            const auto h1 = r.renderTrack (TrackChords), h2 = r.renderTrack (TrackChords);
            r.humanize = false;
            const auto grid = r.renderTrack (TrackChords);
            bool small = h1.size() == grid.size();
            int moved2 = 0;
            for (size_t i = 0; small && i < grid.size(); ++i)
            {
                small = std::abs (h1[i].start - grid[i].start) <= 3 && h1[i].velocity >= 1 && h1[i].velocity <= 127;
                moved2 += h1[i].start != grid[i].start ? 1 : 0;
            }
            ctx.check (h1 == h2 && small && moved2 > 0, "Humanize: klein (<= 3 Ticks), wiederholbar, aus = auf dem Raster");
            bool gridOk = true;
            for (const auto& n : grid) gridOk = gridOk && n.start % 8 == 0;
            ctx.check (gridOk, "ohne Humanize liegen alle Akkord-Einsätze auf dem Raster");
            // Slides
            int slides = 0, overlapOk = 0;
            for (std::uint32_t seed = 1; seed < 60; ++seed)
            {
                Settings sd = st;
                sd.style = 2;          // DRILL: viele Slides
                r.loadEntry (sd, Key::single (seed));
                const auto& raw = r.idea().bass;
                const auto bass = r.renderTrack (TrackBass);
                for (size_t i = 0; i + 1 < raw.size() && i + 1 < bass.size(); ++i)
                    if (raw[i].slide)
                    {
                        ++slides;
                        const int end = bass[i].start + bass[i].length;
                        if (end > bass[i + 1].start && end <= bass[i + 1].start + 6) ++overlapOk;
                    }
            }
            ctx.check (slides > 0 && overlapOk == slides, "Bass-Slides überlappen den nächsten Ton kurz (" + juce::String (overlapOk) + "/" + juce::String (slides) + ")");
        }

        // Zustand
        {
            IdeaSession a;
            a.setRandomSeed (3);
            for (int i = 0; i < 5; ++i) a.newIdea();
            a.toggleFavorite();
            a.back();
            a.setLocked (Part::Rhythm, true);
            a.track (TrackBass).octave = -1;
            a.track (TrackChords).sound = "Moonlit Pad";
            a.track (TrackMelody).mute = true;
            a.humanize = true; a.loop = false; a.level = 55; a.panelOpen = true;
            const auto tree = a.toTree();
            IdeaSession b;
            ctx.check (b.fromTree (tree), "Zustand lesen");
            bool same = fingerprint (a.idea()) == fingerprint (b.idea()) && a.historySize() == b.historySize() && a.historyPos() == b.historyPos()
                        && b.isLocked (Part::Rhythm) && b.humanize && ! b.loop && b.level == 55 && b.panelOpen;
            for (int t = 0; t < 3; ++t) same = same && a.trackOptions (t) == b.trackOptions (t);
            for (int i = 0; i < a.historySize(); ++i) same = same && a.entry (i).key == b.entry (i).key && a.entry (i).favorite == b.entry (i).favorite;
            ctx.check (same, "Zustand: Idee, Verlauf, Favoriten, Sperren, Spuren gleich");
            IdeaSession c;
            const auto fpc = fingerprint (c.idea());
            ctx.check (! c.fromTree (juce::ValueTree ("IDEAGEN")) && fingerprint (c.idea()) == fpc, "leerer IDEA-Zustand ändert nichts");
        }
    }

    //==============================================================================
    static void midiTests (Ctx& ctx)
    {
        ctx.begin ("IDEA MIDI-Export: Format 1, Rundreise, Drag-Ordner");
        IdeaSession s;
        Settings st;
        st.root = 2; st.scale = Scale::Phrygian; st.style = 2; st.bars = 8; st.density = 60; st.mood = Mood::Sad;
        s.loadEntry (st, Key::single (777));
        s.track (TrackBass).octave = 1;

        juce::MemoryOutputStream mo;
        const auto mf = buildMidi (s, 142.0);
        ctx.check (mf.writeTo (mo, 1), "MIDI geschrieben");
        const auto* d = static_cast<const unsigned char*> (mo.getData());
        const bool header = mo.getDataSize() > 14 && std::memcmp (d, "MThd", 4) == 0 && d[8] == 0 && d[9] == 1 && d[10] == 0 && d[11] == 4 && d[12] == 0 && d[13] == 96;
        ctx.check (header, "Kopf: Format 1, 4 Spuren (Tempo + Chords/Melody/Bass), 96 Ticks je Viertel");

        juce::MemoryInputStream mi (mo.getData(), mo.getDataSize(), false);
        juce::MidiFile back;
        ctx.check (back.readFrom (mi), "MIDI wieder gelesen");
        ctx.check (back.getNumTracks() == 4, "4 Spuren");
        if (back.getNumTracks() != 4) return;
        double tempo = 0.0;
        int num = 0, den = 0;
        for (const auto* ev : *back.getTrack (0))
        {
            if (ev->message.isTempoMetaEvent()) tempo = 60.0 / ev->message.getTempoSecondsPerQuarterNote();
            if (ev->message.isTimeSignatureMetaEvent()) ev->message.getTimeSignatureInfo (num, den);
        }
        ctx.check (std::abs (tempo - 142.0) < 0.01 && num == 4 && den == 4, "Tempo 142 und 4/4 in Spur 0 (" + juce::String (tempo, 2) + ")");
        bool all = true;
        for (int t = 0; t < 3; ++t)
        {
            auto* tr = back.getTrack (t + 1);
            juce::String name;
            std::vector<Note> got;
            juce::MidiMessageSequence seq (*tr);
            seq.updateMatchedPairs();
            for (int i = 0; i < seq.getNumEvents(); ++i)
            {
                const auto* ev = seq.getEventPointer (i);
                if (ev->message.isTrackNameEvent()) name = ev->message.getTextFromTextMetaEvent();
                if (ev->message.isNoteOn() && ev->noteOffObject != nullptr)
                    got.push_back ({ juce::roundToInt (ev->message.getTimeStamp()), juce::roundToInt (ev->noteOffObject->message.getTimeStamp() - ev->message.getTimeStamp()),
                                     ev->message.getNoteNumber(), ev->message.getVelocity(), false });
            }
            auto want = s.renderTrack (t);
            for (auto& n : want) n.slide = false;
            auto key = [] (const Note& a, const Note& b) { return a.start != b.start ? a.start < b.start : a.pitch < b.pitch; };
            std::sort (got.begin(), got.end(), key);
            std::sort (want.begin(), want.end(), key);
            const bool ok = name == trackName (t) && got == want;
            ctx.check (ok, juce::String ("Spur ") + trackName (t) + ": Name und " + juce::String (static_cast<int> (want.size())) + " Töne gleich");
            all = all && ok;
        }
        {
            const auto one = buildMidi (s, 140.0, 1 << TrackMelody);
            ctx.check (one.getNumTracks() == 2, "nur Melodie: Tempo-Spur + 1 Spur");
        }

        // Drag-Ordner: Datei anlegen, alte aufräumen
        {
            const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ayjax_idea_drag_test");
            dir.deleteRecursively();
            setDragFolderForTests (dir);
            dir.createDirectory();
            for (int i = 0; i < 45; ++i)
            {
                const auto f = dir.getChildFile ("old" + juce::String (i) + ".mid");
                f.replaceWithText ("x");
                f.setLastModificationTime (juce::Time::getCurrentTime() - juce::RelativeTime::hours (i < 10 ? 72 : 1));
            }
            const auto f = writeDragFile (s, 140.0, allTracksMask);
            const int left = dir.findChildFiles (juce::File::findFiles, false, "*.mid").size();
            ctx.check (f.existsAsFile() && f.getFileName().startsWith ("Night Idea Dm DRILL 777"), "Drag-Datei: " + f.getFileName());
            ctx.check (left <= 41, "alte Dateien aufgeräumt (" + juce::String (left) + " übrig)");
            juce::FileInputStream in (f);
            juce::MidiFile check;
            ctx.check (in.openedOk() && check.readFrom (in) && check.getNumTracks() == 4, "Drag-Datei ist gültiges MIDI");
            const auto f2 = writeDragFile (s, 140.0, 1 << TrackBass);
            ctx.check (f2.getFileName().contains ("Bass"), "Drag einer Spur: " + f2.getFileName());
            setDragFolderForTests ({});
            dir.deleteRecursively();
        }
    }

    //==============================================================================
    static void processorTests (Ctx& ctx)
    {
        ctx.begin ("IDEA Vorschau im Prozessor: eigene Stimmen, Stopp, Zustand");
        const double sr = 48000.0;
        auto p = makeProc (sr, 512);
        {
            const juce::ScopedLock sl (p->ideaLock());
            Settings st;
            st.root = 9; st.style = 1; st.bars = 2; st.mood = Mood::Dark;
            p->ideaSession().loadEntry (st, Key::single (4821));
        }
        p->publishIdea();
        p->setIdeaPlaying (true);
        auto out = render (*p, {}, sr, 2.0, 512);
        ctx.check (peak (out) > 0.01f, "Vorschau klingt (Spitze " + juce::String (dB (peak (out)), 1) + " dB)");
        ctx.check (p->synth.voicesPlaying.load() == 0, "Hauptklang bekommt keine Vorschau-Noten (eigene Stimmen)");
        ctx.check (p->isIdeaRunning() && p->previewSounding() > 0, "Sequencer läuft");

        // Host-Note während der Vorschau: Hauptklang spielt sie, die Vorschau läuft weiter
        out = render (*p, { on (sr, 0.05, 50), off (sr, 0.5, 50) }, sr, 0.3, 512);
        ctx.check (p->synth.voicesPlaying.load() >= 1 && p->isIdeaRunning(), "Host-Note und Vorschau gleichzeitig");
        out = render (*p, { off (sr, 0.1, 50) }, sr, 1.0, 512);

        // Stopp: alles aus, Ausklang, dann Ruhe
        p->setIdeaPlaying (false);
        out = render (*p, {}, sr, 5.0, 512);
        ctx.check (p->previewSounding() == 0 && p->previewVoices() == 0 && ! p->isIdeaRunning(), "Stopp: keine Vorschau-Stimme klingt mehr");
        ctx.check (peak (out, static_cast<int> (4.5 * sr)) < 1.0e-3f, "nach dem Stopp still (" + juce::String (dB (peak (out, static_cast<int> (4.5 * sr))), 1) + " dB)");

        // Klang je Spur: "This patch" und Werksklang
        {
            {
                const juce::ScopedLock sl (p->ideaLock());
                p->ideaSession().track (TrackChords).sound = {};
                p->ideaSession().track (TrackMelody).sound = "Soft Lead";
            }
            p->publishIdea (false, true);
            p->setIdeaPlaying (true);
            out = render (*p, {}, sr, 1.5, 256);
            ctx.check (peak (out) > 0.01f, "Vorschau mit eigenem Patch auf den Akkorden");
            p->setIdeaPlaying (false);
            render (*p, {}, sr, 0.2, 256);
        }

        // Host-Takt
        {
            PlayHead ph;
            ph.bpm = 120.0;
            ph.ppq = 1.0;
            p->setPlayHead (&ph);
            p->setIdeaPlaying (true);
            render (*p, {}, sr, 0.5, 512, [&] (int pos) { ph.ppq = 1.0 + pos / sr * 2.0; });
            ctx.check (p->isIdeaFollowingHost(), "folgt dem Takt des Hosts");
            ph.playing = false;
            render (*p, {}, sr, 0.1, 512);
            ctx.check (! p->isIdeaRunning() && ! p->isIdeaPlayRequested(), "Host stoppt -> Vorschau stoppt");
            p->setPlayHead (nullptr);
        }

        // Zustand im Projekt
        {
            {
                const juce::ScopedLock sl (p->ideaLock());
                auto& s = p->ideaSession();
                s.setKeyText ("1234.567.89.10");
                s.toggleFavorite();
                s.track (TrackBass).transpose = 3;
                s.humanize = true;
            }
            juce::MemoryBlock mb;
            p->getStateInformation (mb);
            auto q = makeProc (sr, 512);
            q->setStateInformation (mb.getData(), static_cast<int> (mb.getSize()));
            juce::String ka, kb;
            std::uint64_t fa = 0, fb = 0;
            bool optsSame = false;
            {
                const juce::ScopedLock sa (p->ideaLock());
                const juce::ScopedLock sb (q->ideaLock());
                ka = p->ideaSession().keyText(); kb = q->ideaSession().keyText();
                fa = fingerprint (p->ideaSession().idea()); fb = fingerprint (q->ideaSession().idea());
                optsSame = q->ideaSession().trackOptions (TrackBass).transpose == 3 && q->ideaSession().humanize && q->ideaSession().isFavorite()
                           && q->ideaSession().historySize() == p->ideaSession().historySize();
            }
            ctx.check (ka == kb && fa == fb && optsSame, "Projekt speichern/laden: gleiche Idee " + kb + ", Verlauf und Optionen");

            // altes Projekt (Version 7, ohne IDEA-Generator) lädt weiter
            auto xml = AyjaxNightProcessor::getXmlFromBinary (mb.getData(), static_cast<int> (mb.getSize()));
            ctx.check (xml != nullptr, "Zustand als XML");
            if (xml != nullptr)
            {
                auto tree = juce::ValueTree::fromXml (*xml);
                tree.removeChild (tree.getChildWithName (IdeaSession::treeType), nullptr);
                tree.setProperty ("stateVersion", 7, nullptr);
                juce::MemoryBlock old;
                if (auto x2 = tree.createXml()) AyjaxNightProcessor::copyXmlToBinary (*x2, old);
                auto r = makeProc (sr, 512);
                set (*r, params::Mood, 12.f);
                r->setStateInformation (old.getData(), static_cast<int> (old.getSize()));
                bool valid = false;
                {
                    const juce::ScopedLock sl (r->ideaLock());
                    valid = r->ideaSession().historySize() >= 1 && ! r->ideaSession().idea().melody.empty();
                }
                ctx.check (valid && std::abs (r->getParamReal (params::Mood) - p->getParamReal (params::Mood)) < 0.01f,
                           "altes Projekt (Version 7) lädt: Klang da, IDEA bleibt gültig");
            }
        }

        // Blockgrößen und Mono
        {
            auto m = makeProc (44100.0, 1024, 1);
            m->setIdeaPlaying (true);
            const auto o = render (*m, {}, 44100.0, 1.5, 1024);
            ctx.check (peak (o) > 0.01f && std::isfinite (rms (o)), "Mono, 44,1 kHz, Blöcke 1024: Vorschau ok");
            const auto o2 = render (*m, {}, 44100.0, 0.5, 7);
            ctx.check (std::isfinite (rms (o2)), "Blöcke mit 7 Proben ok");
        }
    }

    void ideaPlayTests (Ctx& ctx)
    {
        sequencerTests (ctx);
        sessionTests (ctx);
        midiTests (ctx);
        processorTests (ctx);
    }
}
