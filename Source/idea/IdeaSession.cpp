#include "IdeaSession.h"
#include "../music/idea/Theory.h"

namespace ayx::idea
{
    const juce::Identifier IdeaSession::treeType { "IDEAGEN" };

    const char* partName (Part p) noexcept
    {
        switch (p)
        {
            case Part::Chords: return "CHORDS";
            case Part::Melody: return "MELODY";
            case Part::Rhythm: return "RHYTHM";
            case Part::Bass:   return "BASS";
            case Part::count:  break;
        }
        return "";
    }

    const char* trackName (int t) noexcept
    {
        static const char* names[TrackCount] = { "Chords", "Melody", "Bass" };
        return names[juce::jlimit (0, TrackCount - 1, t)];
    }

    juce::String rootName (int root)
    {
        static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return names[((root % 12) + 12) % 12];
    }

    juce::String styleName (int style)
    {
        const auto& st = defaultProfiles().styles;
        if (style < 0 || style >= static_cast<int> (st.size())) return "?";
        return juce::String (st[static_cast<size_t> (style)].name).toUpperCase();
    }

    namespace
    {
        Settings defaultSettings()
        {
            Settings s;
            s.root = 9;                     // A-Moll: liegt gut für Melodie und 808
            s.scale = Scale::NaturalMinor;
            s.style = 0;
            s.bars = 4;
            s.density = 50;
            s.mood = Mood::Dark;
            return s;
        }

        Settings sanitize (Settings s)
        {
            s.root = ((s.root % 12) + 12) % 12;
            s.scale = static_cast<Scale> (juce::jlimit (0, static_cast<int> (Scale::count) - 1, static_cast<int> (s.scale)));
            s.mood = static_cast<Mood> (juce::jlimit (0, static_cast<int> (Mood::count) - 1, static_cast<int> (s.mood)));
            s.style = juce::jlimit (0, std::max (0, static_cast<int> (defaultProfiles().styles.size()) - 1), s.style);
            s.bars = s.bars <= 2 ? 2 : (s.bars <= 4 ? 4 : 8);
            s.density = juce::jlimit (0, 100, s.density);
            return s;
        }

        std::uint32_t randomSeed (juce::Random& r) { return static_cast<std::uint32_t> (1 + r.nextInt (static_cast<int> (maxSeed))); }
    }

    Key IdeaSession::randomKey (juce::Random& r) { return Key::single (randomSeed (r)); }

    IdeaSession::IdeaSession()
    {
        history.push_back ({ defaultSettings(), randomKey (random), false });
        pos = 0;
        tracks[TrackChords].sound = "Felt Night";
        tracks[TrackMelody].sound = "Round Pluck";
        tracks[TrackBass].sound = "Night 808";
        regenerate();
    }

    void IdeaSession::regenerate()
    {
        current = generate (settings(), key(), defaultProfiles());
        ++serial;
    }

    void IdeaSession::trimHistory()
    {
        while (static_cast<int> (history.size()) > maxHistory)
        {
            int victim = -1;
            for (int i = 0; i < static_cast<int> (history.size()) && victim < 0; ++i)
                if (i != pos && ! history[static_cast<size_t> (i)].favorite) victim = i;
            if (victim < 0) victim = pos == 0 ? 1 : 0;
            history.erase (history.begin() + victim);
            if (victim < pos) --pos;
        }
    }

    void IdeaSession::push (const Settings& s, const Key& k)
    {
        history.push_back ({ sanitize (s), k, false });
        pos = static_cast<int> (history.size()) - 1;
        trimHistory();
        regenerate();
    }

    void IdeaSession::newIdea()
    {
        Key k = key();
        // nicht gesperrte Bereiche bekommen einen gemeinsamen neuen Seed (kurzer Schlüssel), gesperrte behalten ihren
        const std::uint32_t fresh = randomSeed (random);
        k.chords = isLocked (Part::Chords) ? k.chords : fresh;
        k.melody = isLocked (Part::Melody) ? k.melody : fresh;
        k.rhythm = isLocked (Part::Rhythm) ? k.rhythm : fresh;
        k.bass   = isLocked (Part::Bass)   ? k.bass   : fresh;
        push (settings(), k);
    }

    void IdeaSession::renew (Part p)
    {
        Key k = key();
        auto fresh = [this] (std::uint32_t old)
        {
            std::uint32_t s = randomSeed (random);
            while (s == old) s = randomSeed (random);
            return s;
        };
        switch (p)
        {
            case Part::Chords: k.chords = fresh (k.chords); break;
            case Part::Melody: k.melody = fresh (k.melody); break;
            case Part::Rhythm: k.rhythm = fresh (k.rhythm); break;
            case Part::Bass:   k.bass   = fresh (k.bass); break;
            case Part::count:  break;
        }
        push (settings(), k);
    }

    void IdeaSession::setSettings (const Settings& s)
    {
        const auto clean = sanitize (s);
        if (clean == settings()) return;
        auto& e = history[static_cast<size_t> (pos)];
        if (e.favorite) { push (clean, e.key); return; }        // Favorit bleibt, wie er war
        e.settings = clean;
        regenerate();
    }

    bool IdeaSession::setKeyText (const juce::String& text)
    {
        Key k;
        if (! Key::fromString (text.trim().toStdString(), k)) return false;
        for (auto v : { k.chords, k.melody, k.rhythm, k.bass })
            if (v < 1 || v > maxSeed) return false;
        if (k == key()) return true;
        push (settings(), k);
        return true;
    }

    void IdeaSession::loadEntry (const Settings& s, const Key& k) { push (s, k); }

    void IdeaSession::back()    { if (canBack()) { --pos; regenerate(); } }
    void IdeaSession::forward() { if (canForward()) { ++pos; regenerate(); } }

    void IdeaSession::jumpTo (int index)
    {
        if (index < 0 || index >= static_cast<int> (history.size()) || index == pos) return;
        pos = index;
        regenerate();
    }

    void IdeaSession::toggleFavorite()
    {
        auto& e = history[static_cast<size_t> (pos)];
        e.favorite = ! e.favorite;
        ++serial;
    }

    //==============================================================================
    std::vector<Note> IdeaSession::renderTrack (int t) const
    {
        const auto& src = t == TrackChords ? current.chordNotes : (t == TrackMelody ? current.melody : current.bass);
        const auto& opt = tracks[static_cast<size_t> (juce::jlimit (0, TrackCount - 1, t))];
        const int total = current.totalTicks();
        const int shiftSemis = opt.octave * 12 + opt.transpose;
        std::vector<Note> out;
        out.reserve (src.size());
        for (size_t i = 0; i < src.size(); ++i)
        {
            Note n = src[i];
            n.pitch = juce::jlimit (0, 127, n.pitch + shiftSemis);
            if (n.slide)
            {
                // in den nächsten Ton gleiten: kurz überlappen, damit ein Mono-Bass (808) mit Legato gleitet
                for (size_t j = i + 1; j < src.size(); ++j)
                    if (src[j].start > n.start)
                    {
                        const int end = std::min (src[j].start + 6, src[j].start + src[j].length - 1);
                        if (end > n.start + n.length) n.length = end - n.start;
                        break;
                    }
            }
            if (humanize)
            {
                // gleicher Einsatz = gleiche Verschiebung (Akkorde bleiben zusammen), Anschlag je Ton etwas anders
                Rng rt (mixSeed (key().rhythm, static_cast<std::uint64_t> (t) + 101u, static_cast<std::uint64_t> (n.start)));
                Rng rv (mixSeed (key().melody, static_cast<std::uint64_t> (t) + 211u, static_cast<std::uint64_t> (n.start) * 131u + static_cast<std::uint64_t> (n.pitch)));
                const int dt = n.start == 0 ? rt.range (0, 3) : rt.range (-3, 3);
                n.start = std::max (0, n.start + dt);
                n.velocity = juce::jlimit (1, 127, n.velocity + rv.range (-9, 9));
            }
            if (n.start + n.length > total) n.length = total - n.start;
            if (n.length < 1) continue;
            out.push_back (n);
        }
        std::stable_sort (out.begin(), out.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });
        return out;
    }

    juce::String IdeaSession::describe() const
    {
        const auto& s = settings();
        return rootName (s.root) + " " + juce::String (scaleName (s.scale)).toLowerCase() + "  ·  " + styleName (s.style)
             + "  ·  " + juce::String (moodName (s.mood)).toUpperCase() + "  ·  " + juce::String (s.bars) + " bars";
    }

    juce::String IdeaSession::fileStem() const
    {
        const auto& s = settings();
        const juce::String chordName = rootName (s.root) + (s.scale == Scale::Major ? "" : "m");
        return "Night Idea " + chordName + " " + styleName (s.style) + " " + keyText();
    }

    //==============================================================================
    juce::ValueTree IdeaSession::toTree() const
    {
        juce::ValueTree t (treeType);
        t.setProperty ("version", treeVersion, nullptr);
        t.setProperty ("pos", pos, nullptr);
        t.setProperty ("humanize", humanize, nullptr);
        t.setProperty ("loop", loop, nullptr);
        t.setProperty ("open", panelOpen, nullptr);
        t.setProperty ("level", level, nullptr);
        juce::String lk;
        for (bool b : locks) lk << (b ? "1" : "0");
        t.setProperty ("locks", lk, nullptr);
        for (int i = 0; i < TrackCount; ++i)
        {
            const auto& o = tracks[static_cast<size_t> (i)];
            juce::ValueTree c ("TRACK");
            c.setProperty ("name", trackName (i), nullptr);
            c.setProperty ("octave", o.octave, nullptr);
            c.setProperty ("transpose", o.transpose, nullptr);
            c.setProperty ("mute", o.mute, nullptr);
            c.setProperty ("sound", o.sound, nullptr);
            t.appendChild (c, nullptr);
        }
        for (const auto& e : history)
        {
            juce::ValueTree c ("ENTRY");
            c.setProperty ("root", e.settings.root, nullptr);
            c.setProperty ("scale", static_cast<int> (e.settings.scale), nullptr);
            c.setProperty ("style", styleName (e.settings.style), nullptr);
            c.setProperty ("bars", e.settings.bars, nullptr);
            c.setProperty ("density", e.settings.density, nullptr);
            c.setProperty ("mood", static_cast<int> (e.settings.mood), nullptr);
            c.setProperty ("key", juce::String (e.key.toString()), nullptr);
            c.setProperty ("fav", e.favorite, nullptr);
            t.appendChild (c, nullptr);
        }
        return t;
    }

    bool IdeaSession::fromTree (const juce::ValueTree& t)
    {
        if (! t.hasType (treeType)) return false;
        std::vector<HistoryEntry> list;
        for (const auto& c : t)
        {
            if (! c.hasType ("ENTRY")) continue;
            HistoryEntry e;
            e.settings.root = c.getProperty ("root", 9);
            e.settings.scale = static_cast<Scale> (static_cast<int> (c.getProperty ("scale", 0)));
            const int st = defaultProfiles().styleIndex (c.getProperty ("style", "").toString().toUpperCase().toStdString());
            e.settings.style = st >= 0 ? st : 0;
            e.settings.bars = c.getProperty ("bars", 4);
            e.settings.density = c.getProperty ("density", 50);
            e.settings.mood = static_cast<Mood> (static_cast<int> (c.getProperty ("mood", 0)));
            e.settings = sanitize (e.settings);
            if (! Key::fromString (c.getProperty ("key", "").toString().toStdString(), e.key)) continue;
            e.favorite = c.getProperty ("fav", false);
            list.push_back (e);
        }
        if (list.empty()) return false;

        history = std::move (list);
        pos = juce::jlimit (0, static_cast<int> (history.size()) - 1, static_cast<int> (t.getProperty ("pos", 0)));
        humanize = t.getProperty ("humanize", false);
        loop = t.getProperty ("loop", true);
        panelOpen = t.getProperty ("open", false);
        level = juce::jlimit (0, 100, static_cast<int> (t.getProperty ("level", 80)));
        const auto lk = t.getProperty ("locks", "").toString();
        for (size_t i = 0; i < locks.size(); ++i) locks[i] = lk.length() > static_cast<int> (i) && lk[static_cast<int> (i)] == '1';
        int ti = 0;
        for (const auto& c : t)
        {
            if (! c.hasType ("TRACK") || ti >= TrackCount) continue;
            auto& o = tracks[static_cast<size_t> (ti++)];
            o.octave = juce::jlimit (-2, 2, static_cast<int> (c.getProperty ("octave", 0)));
            o.transpose = juce::jlimit (-12, 12, static_cast<int> (c.getProperty ("transpose", 0)));
            o.mute = c.getProperty ("mute", false);
            o.sound = c.getProperty ("sound", "").toString();
        }
        trimHistory();
        regenerate();
        return true;
    }
}
