#include "Macros.h"

#include <cmath>

namespace ayx
{
    using namespace params;

    namespace
    {
        const char* const macroIds[NumMacros] = { "mood", "space", "grit", "motion" };
        const juce::Identifier tableType { "MACROS" }, entryType { "MAP" };
    }

    const char* MacroTable::macroId (int m) { return macroIds[juce::jlimit (0, NumMacros - 1, m)]; }

    int MacroTable::macroFromId (const juce::String& s)
    {
        for (int m = 0; m < NumMacros; ++m)
            if (s.equalsIgnoreCase (macroIds[m])) return m;
        return -1;
    }

    void MacroTable::set (int macro, int target, float d, float c)
    {
        if (macro < 0 || macro >= NumMacros || target < 0 || target >= params::Count) return;
        for (int i = 0; i < count; ++i)
        {
            auto& e = entries[static_cast<size_t> (i)];
            if (e.macro == macro && e.target == target)
            {
                if (std::abs (d) < 1.0e-6f)
                {
                    for (int j = i; j < count - 1; ++j) entries[static_cast<size_t> (j)] = entries[static_cast<size_t> (j + 1)];
                    --count;
                }
                else { e.depth = d; e.curve = c; }
                return;
            }
        }
        if (std::abs (d) < 1.0e-6f || count >= maxEntries) return;
        entries[static_cast<size_t> (count++)] = { macro, target, juce::jlimit (-1.f, 1.f, d), juce::jlimit (0.2f, 5.f, c) };
    }

    const MacroEntry* MacroTable::find (int macro, int target) const
    {
        for (int i = 0; i < count; ++i)
            if (entries[static_cast<size_t> (i)].macro == macro && entries[static_cast<size_t> (i)].target == target)
                return &entries[static_cast<size_t> (i)];
        return nullptr;
    }

    float MacroTable::shape (float m, float curve) noexcept
    {
        const float x = juce::jlimit (-1.f, 1.f, 2.f * m - 1.f);
        return std::copysign (std::pow (std::abs (x), curve), x);
    }

    void MacroTable::apply (const float* macroValues, float* norm) const noexcept
    {
        for (int i = 0; i < count; ++i)
        {
            const auto& e = entries[static_cast<size_t> (i)];
            norm[e.target] += e.depth * shape (macroValues[e.macro], e.curve);
        }
        for (int i = 0; i < count; ++i)
        {
            const auto t = entries[static_cast<size_t> (i)].target;
            norm[t] = juce::jlimit (0.f, 1.f, norm[t]);
        }
    }

    juce::ValueTree MacroTable::toTree() const
    {
        juce::ValueTree t (tableType);
        for (int i = 0; i < count; ++i)
        {
            const auto& e = entries[static_cast<size_t> (i)];
            juce::ValueTree c (entryType);
            c.setProperty ("macro", macroId (e.macro), nullptr);
            c.setProperty ("param", params::def (e.target).id, nullptr);
            c.setProperty ("depth", static_cast<double> (e.depth), nullptr);
            c.setProperty ("curve", static_cast<double> (e.curve), nullptr);
            t.appendChild (c, nullptr);
        }
        return t;
    }

    MacroTable MacroTable::fromTree (const juce::ValueTree& t)
    {
        MacroTable m;
        for (const auto& c : t)
        {
            const int macro = macroFromId (c.getProperty ("macro").toString());
            const int target = params::indexOf (c.getProperty ("param").toString());
            if (macro < 0 || target < 0) continue;     // unbekannte Einträge (neuere Version) überspringen
            m.set (macro, target, static_cast<float> (c.getProperty ("depth", 0.0)), static_cast<float> (c.getProperty ("curve", 1.0)));
        }
        return m;
    }

    MacroTable MacroTable::defaults()
    {
        MacroTable m;
        for (int L = 0; L < 2; ++L)
        {
            // MOOD: dunkel <-> hell (beide Layer, jede Engine)
            m.set (MacroMood, lp (L, ACutoff),     0.30f, 1.1f);
            m.set (MacroMood, lp (L, ABellBright), 0.38f, 1.0f);
            m.set (MacroMood, lp (L, APluckDamp), -0.38f, 1.0f);
            m.set (MacroMood, lp (L, APadMorph),   0.18f, 1.0f);
            m.set (MacroMood, lp (L, AAirVowel),  -0.30f, 1.0f);
            m.set (MacroMood, lp (L, AFenvAmt),    0.12f, 1.0f);
            m.set (MacroMood, lp (L, AKeysTone),   0.30f, 1.0f);
            m.set (MacroMood, lp (L, AVoxFormant), 0.12f, 1.0f);
            // MOTION: mehr Körner = lebendiger
            m.set (MacroMotion, lp (L, AGrainDensity), 0.25f, 1.0f);
            m.set (MacroMood, lp (L, ATineTone), 0.30f, 1.0f);
            m.set (MacroGrit, lp (L, ATineBark), 0.30f, 1.0f);
            m.set (MacroMood, lp (L, ABodyTone), 0.30f, 1.0f);
            m.set (MacroMotion, lp (L, ABodyLife), 0.20f, 1.0f);
        }
        m.set (MacroMood, TapeTone,    -0.25f, 1.0f);
        m.set (MacroMood, RevDamp,      0.25f, 1.0f);
        // SPACE: trocken <-> riesig
        m.set (MacroSpace, RevMix,      0.40f, 1.0f);
        m.set (MacroSpace, RevSize,     0.35f, 1.0f);
        m.set (MacroSpace, RevDecay,    0.30f, 1.2f);
        m.set (MacroSpace, RevPredelay, 0.15f, 1.0f);
        m.set (MacroSpace, DlyMix,      0.30f, 1.6f);
        m.set (MacroSpace, Width,       0.30f, 1.0f);
        // GRIT: sauber <-> kaputt
        m.set (MacroGrit, TapeDrive,    0.55f, 1.0f);
        m.set (MacroGrit, TapeCrush,    0.60f, 2.5f);
        m.set (MacroGrit, TapeNoise,    0.35f, 1.0f);
        m.set (MacroGrit, TapeTone,     0.30f, 1.0f);
        m.set (MacroGrit, WobDepth,     0.50f, 1.4f);
        m.set (MacroGrit, AtmosLevel,   0.30f, 1.0f);
        // MOTION: still <-> lebendig
        m.set (MacroMotion, DriftPitch,  0.22f, 1.0f);
        m.set (MacroMotion, DriftCutoff, 0.45f, 1.0f);
        m.set (MacroMotion, DriftPan,    0.50f, 1.0f);
        m.set (MacroMotion, DriftRate,   0.15f, 1.0f);
        m.set (MacroMotion, ChoMix,      0.45f, 1.3f);
        return m;
    }

    bool MacroTable::operator== (const MacroTable& o) const noexcept
    {
        if (count != o.count) return false;
        for (int i = 0; i < count; ++i)
        {
            const auto& a = entries[static_cast<size_t> (i)];
            const auto& b = o.entries[static_cast<size_t> (i)];
            if (a.macro != b.macro || a.target != b.target || std::abs (a.depth - b.depth) > 1.0e-5f || std::abs (a.curve - b.curve) > 1.0e-5f)
                return false;
        }
        return true;
    }

    //==============================================================================
    void MacroSlot::publish (const MacroTable& t) noexcept
    {
        seq.fetch_add (1, std::memory_order_acq_rel);          // ungerade: wird geschrieben
        for (int i = 0; i < t.count; ++i)
        {
            const auto& e = t.entries[static_cast<size_t> (i)];
            macro[static_cast<size_t> (i)].store (e.macro, std::memory_order_relaxed);
            target[static_cast<size_t> (i)].store (e.target, std::memory_order_relaxed);
            depth[static_cast<size_t> (i)].store (e.depth, std::memory_order_relaxed);
            curve[static_cast<size_t> (i)].store (e.curve, std::memory_order_relaxed);
        }
        count.store (t.count, std::memory_order_relaxed);
        seq.fetch_add (1, std::memory_order_release);          // gerade: fertig
    }

    bool MacroSlot::tryRead (MacroTable& out) const noexcept
    {
        const unsigned s0 = seq.load (std::memory_order_acquire);
        if ((s0 & 1u) != 0u) return false;
        MacroTable t;
        t.count = juce::jlimit (0, MacroTable::maxEntries, count.load (std::memory_order_relaxed));
        for (int i = 0; i < t.count; ++i)
        {
            auto& e = t.entries[static_cast<size_t> (i)];
            e.macro  = juce::jlimit (0, NumMacros - 1, macro[static_cast<size_t> (i)].load (std::memory_order_relaxed));
            e.target = juce::jlimit (0, params::Count - 1, target[static_cast<size_t> (i)].load (std::memory_order_relaxed));
            e.depth  = depth[static_cast<size_t> (i)].load (std::memory_order_relaxed);
            e.curve  = curve[static_cast<size_t> (i)].load (std::memory_order_relaxed);
        }
        std::atomic_thread_fence (std::memory_order_acquire);
        if (seq.load (std::memory_order_relaxed) != s0) return false;
        out = t;
        return true;
    }

    MacroTable MacroSlot::read() const noexcept
    {
        MacroTable t;
        while (! tryRead (t)) {}
        return t;
    }
}
