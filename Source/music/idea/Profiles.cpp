#include "Profiles.h"
#include "MiniJson.h"

namespace ayx::idea
{
    namespace
    {
        int kindIndex (const std::string& n)
        {
            for (int k = 0; k < static_cast<int> (ChordKind::count); ++k)
                if (n == chordKindName (static_cast<ChordKind> (k))) return k;
            return -1;
        }

        void readInts (const json::Value& v, std::vector<int>& out)
        {
            out.clear();
            for (const auto& x : v.arr) out.push_back (x.asInt());
        }

        void readMood3 (const json::Value& v, std::array<int, 3>& out)
        {
            if (! v.isObject()) return;
            for (int m = 0; m < 3; ++m)
            {
                const auto& x = v[moodName (static_cast<Mood> (m))];
                if (x.isNumber()) out[static_cast<size_t> (m)] = x.asInt();
            }
        }

        void readProgressions (const json::Value& v, std::vector<Progression>& out)
        {
            for (const auto& p : v.arr)
            {
                Progression pr;
                readInts (p["degrees"], pr.degrees);
                if (p.has ("halfBars")) readInts (p["halfBars"], pr.halfBars);
                pr.weight = p["weight"].asInt (1);
                readMood3 (p["mood"], pr.moodWeight);
                if (! pr.degrees.empty() && (pr.halfBars.empty() || pr.halfBars.size() == pr.degrees.size())) out.push_back (pr);
            }
        }

        void readPatterns (const json::Value& v, std::vector<Pattern>& out)
        {
            for (const auto& p : v.arr)
            {
                Pattern pt;
                pt.name = p["name"].asString();
                pt.steps = p["steps"].asString();
                pt.weight = p["weight"].asInt (1);
                if (pt.steps.size() == static_cast<size_t> (stepsPerBar)) out.push_back (pt);
            }
        }

        void readKinds (const json::Value& v, std::array<int, static_cast<size_t> (ChordKind::count)>& out)
        {
            for (const auto& [name, val] : v.obj)
            {
                const int k = kindIndex (name);
                if (k >= 0) out[static_cast<size_t> (k)] = val.asInt();
            }
        }
    }

    bool Profiles::load (std::string_view text, std::string* error)
    {
        json::Value root;
        if (! json::parse (text, root, error)) return false;
        version = root["version"].asInt (1);
        candidates = root["candidates"].asInt (30);

        const auto& sc = root["score"];
        score.chordToneStrong = sc["chordToneStrong"].asInt (score.chordToneStrong);
        score.leaps = sc["leaps"].asInt (score.leaps);
        score.repetition = sc["repetition"].asInt (score.repetition);
        score.range = sc["range"].asInt (score.range);
        score.rests = sc["rests"].asInt (score.rests);
        score.variety = sc["variety"].asInt (score.variety);
        score.ending = sc["ending"].asInt (score.ending);
        score.sameNote = sc["sameNote"].asInt (score.sameNote);
        score.stepwise = sc["stepwise"].asInt (score.stepwise);
        score.contour = sc["contour"].asInt (score.contour);

        for (int m = 0; m < 3; ++m)
        {
            const auto& mv = root["moods"][moodName (static_cast<Mood> (m))];
            auto& mr = moods[static_cast<size_t> (m)];
            mr.chordKinds.fill (100);
            readKinds (mv["chordKinds"], mr.chordKinds);
            mr.densityShift = mv["densityShift"].asInt();
            mr.registerShift = mv["registerShift"].asInt();
            mr.majorDominant = mv["majorDominant"].asInt();
        }

        styles.clear();
        for (const auto& sv : root["styles"].arr)
        {
            StyleProfile st;
            st.name = sv["name"].asString ("?");
            st.bpm = sv["bpm"].asInt (120);
            readProgressions (sv["progressions"], st.progressions);
            readProgressions (sv["progressionsMajor"], st.progressionsMajor);
            if (sv["harmonicRhythm"].isArray() && sv["harmonicRhythm"].arr.size() == 3)
                for (size_t k = 0; k < 3; ++k) st.harmonicRhythm[k] = sv["harmonicRhythm"].arr[k].asInt();
            st.chordKinds.fill (0);
            readKinds (sv["chordKinds"], st.chordKinds);
            readPatterns (sv["chordPatterns"], st.chordPatterns);
            readPatterns (sv["bassPatterns"], st.bassPatterns);
            st.bassSlide = sv["bassSlide"].asInt (20);

            const auto& reg = sv["register"];
            st.chordLow = reg["chordLow"].asInt (48); st.chordHigh = reg["chordHigh"].asInt (72);
            st.bassLow = reg["bassLow"].asInt (24);   st.bassHigh = reg["bassHigh"].asInt (36);

            const auto& mv = sv["melody"];
            auto& m = st.melody;
            if (mv["motifBars"].isArray() && mv["motifBars"].arr.size() == 2)
                for (size_t k = 0; k < 2; ++k) m.motifBars[k] = mv["motifBars"].arr[k].asInt();
            m.notesMin = mv["notesMin"].asInt (m.notesMin);     m.notesMax = mv["notesMax"].asInt (m.notesMax);
            m.restMin = mv["restMin"].asInt (m.restMin);        m.restMax = mv["restMax"].asInt (m.restMax);
            m.maxLeap = mv["maxLeap"].asInt (m.maxLeap);        m.leapChance = mv["leapChance"].asInt (m.leapChance);
            m.syncopation = mv["syncopation"].asInt (m.syncopation);
            m.triplets = mv["triplets"].asInt (m.triplets);     m.longNotes = mv["longNotes"].asInt (m.longNotes);
            m.descend = mv["descend"].asInt (m.descend);
            m.lowestNote = reg["melodyLow"].asInt (60);         m.highestNote = reg["melodyHigh"].asInt (84);

            if (st.progressions.empty() || st.chordPatterns.empty() || st.bassPatterns.empty())
            {
                if (error != nullptr) *error = "Stil " + st.name + ": Akkordfolgen oder Muster fehlen";
                return false;
            }
            if (st.progressionsMajor.empty()) st.progressionsMajor = st.progressions;
            styles.push_back (st);
        }
        if (styles.empty())
        {
            if (error != nullptr) *error = "keine Stile";
            return false;
        }
        return true;
    }

    int Profiles::styleIndex (const std::string& name) const noexcept
    {
        for (size_t k = 0; k < styles.size(); ++k) if (styles[k].name == name) return static_cast<int> (k);
        return -1;
    }
}
