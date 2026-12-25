#include "SourceLibrary.h"
#include "PresetLibrary.h"
#include "NightSources.h"

#include <cmath>

namespace ayx
{
    using namespace params;

    const juce::StringArray& SourceLibrary::families()
    {
        static const juce::StringArray f { "Piano", "Organ", "Acoustic", "Plucks", "Pads", "Choirs", "Leads", "Formant", "Particles", "Bass" };
        return f;
    }

    juce::String SourceLibrary::familyOf (int engine)
    {
        // BELL, PLUCK, PAD, AIR, KEYS, FORMANT, GRAIN, TINE, BODY
        static const char* f[] = { "Bells", "Plucks", "Pads", "Choirs", "Piano", "Formant", "Particles", "E-Piano", "Acoustic" };
        return f[juce::jlimit (0, 8, engine)];
    }

    bool SourceLibrary::parse (const juce::String& json, Source& out, juce::String& error)
    {
        const auto v = juce::JSON::parse (json);
        auto* obj = v.getDynamicObject();
        if (obj == nullptr) { error = "kein JSON-Objekt"; return false; }
        out.name = obj->getProperty ("name").toString();
        out.family = obj->getProperty ("family").toString();
        if (out.name.isEmpty()) { error = "Name fehlt"; return false; }

        // als Preset mit Layer A lesen: dieselben Regeln (Bereiche, Auswahl-Namen) wie bei Presets
        auto* prm = obj->getProperty ("params").getDynamicObject();
        if (prm == nullptr) { error = "params fehlt"; return false; }
        juce::DynamicObject::Ptr pre (new juce::DynamicObject());
        juce::DynamicObject::Ptr pp (new juce::DynamicObject());
        for (const auto& nv : prm->getProperties()) pp->setProperty ("a_" + nv.name.toString(), nv.value);
        pre->setProperty ("name", out.name);
        pre->setProperty ("category", "Keys");
        pre->setProperty ("params", juce::var (pp.get()));
        Preset p;
        if (! PresetLibrary::parse (juce::JSON::toString (juce::var (pre.get())), p, error)) return false;
        for (int k = 0; k < LayerStride; ++k) out.values[static_cast<size_t> (k)] = p.values[static_cast<size_t> (AEngine + k)];
        if (out.family.isEmpty()) out.family = familyOf (juce::roundToInt (out.values[0]));
        return true;
    }

    const juce::Array<Source>& SourceLibrary::all()
    {
        static const juce::Array<Source> list = []
        {
            juce::Array<Source> l;
            juce::StringArray files;
            for (int i = 0; i < NightSources::namedResourceListSize; ++i)
            {
                int size = 0;
                const char* data = NightSources::getNamedResource (NightSources::namedResourceList[i], size);
                if (data == nullptr) continue;
                Source s;
                juce::String err;
                if (parse (juce::String::fromUTF8 (data, size), s, err))
                {
                    l.add (s);
                    files.add (NightSources::getNamedResourceOriginalFilename (NightSources::namedResourceList[i]));
                }
                else
                {
                    DBG ("Klang-Fehler in " << NightSources::namedResourceList[i] << ": " << err);
                    jassertfalse;
                }
            }
            juce::Array<int> order;
            for (int i = 0; i < l.size(); ++i) order.add (i);
            std::sort (order.begin(), order.end(), [&] (int a, int b)
            {
                const int fa = families().indexOf (l.getReference (a).family), fb = families().indexOf (l.getReference (b).family);
                if (fa != fb) return fa < fb;
                return files[a].compareNatural (files[b]) < 0;
            });
            juce::Array<Source> sorted;
            for (int i : order) sorted.add (l.getReference (i));
            return sorted;
        }();
        return list;
    }

    int SourceLibrary::indexOf (const juce::String& name)
    {
        const auto& l = all();
        for (int i = 0; i < l.size(); ++i)
            if (l.getReference (i).name == name) return i;
        return -1;
    }

    namespace
    {
        bool ignored (int k) noexcept { return k == AOn - AEngine || k == ALevel - AEngine || k == APan - AEngine; }
    }

    int SourceLibrary::match (const std::array<float, Count>& values, int layer)
    {
        const auto& l = all();
        for (int i = 0; i < l.size(); ++i)
        {
            bool same = true;
            for (int k = 0; k < LayerStride && same; ++k)
            {
                if (ignored (k)) continue;
                const float a = values[static_cast<size_t> (lp (layer, AEngine + k))], b = l.getReference (i).values[static_cast<size_t> (k)];
                same = std::abs (a - b) <= 1.0e-3f * std::max (1.f, std::abs (b));
            }
            if (same) return i;
        }
        return -1;
    }

    void SourceLibrary::applyTo (const Source& s, std::array<float, Count>& values, int layer)
    {
        for (int k = 0; k < LayerStride; ++k)
            if (k != AOn - AEngine && k != APan - AEngine)
                values[static_cast<size_t> (lp (layer, AEngine + k))] = s.values[static_cast<size_t> (k)];
        values[static_cast<size_t> (lp (layer, AOn))] = 1.f;
    }
}
