#include "PresetLibrary.h"
#include "NightPresets.h"

namespace ayx
{
    namespace
    {
        juce::File& testRoot() { static juce::File f; return f; }
        juce::File favFile() { return PresetLibrary::userRoot().getParentDirectory().getChildFile ("favorites.txt"); }
    }

    const juce::StringArray& PresetLibrary::categories()
    {
        static const juce::StringArray c { "Keys", "Pads", "Plucks", "Leads", "Bass" };
        return c;
    }

    bool PresetLibrary::parse (const juce::String& json, Preset& out, juce::String& error)
    {
        juce::var root;
        const auto res = juce::JSON::parse (json, root);
        if (res.failed()) { error = res.getErrorMessage(); return false; }
        if (! root.isObject()) { error = "not an object"; return false; }

        out.name = root.getProperty ("name", "").toString().trim();
        out.category = root.getProperty ("category", "").toString().trim();
        // alte Gruppen (bis v3) einer der fünf heutigen zuordnen, damit eigene Presets weiter laden
        if (out.category == "Vox" || out.category == "Formant" || out.category == "Air" || out.category == "Textures") out.category = "Pads";
        else if (out.category == "Bells") out.category = "Plucks";
        else if (out.category == "Future" || out.category == "Layers") out.category = "Pads";
        if (out.name.isEmpty()) { error = "missing name"; return false; }
        if (! categories().contains (out.category)) { error = "unknown category '" + out.category + "'"; return false; }

        for (const auto& d : params::defs()) out.values[static_cast<size_t> (d.index)] = d.def;

        if (auto* obj = root.getProperty ("params", juce::var()).getDynamicObject())
        {
            for (const auto& prop : obj->getProperties())
            {
                const int idx = params::indexOf (prop.name.toString());
                if (idx < 0) { error = "unknown parameter '" + prop.name.toString() + "'"; return false; }
                const auto& d = params::def (idx);
                float v = 0.f;
                if (prop.value.isString())
                {
                    auto name = prop.value.toString().toUpperCase();
                    if (name == "VOX") name = "FORMANT";            // alter Name (bis v3), eigene Presets laden weiter
                    const int ci = params::choicesFor (idx).indexOf (name);
                    if (ci < 0) { error = "bad value for " + d.id; return false; }
                    v = static_cast<float> (ci);
                }
                else if (prop.value.isBool()) v = static_cast<bool> (prop.value) ? 1.f : 0.f;
                else v = static_cast<float> (static_cast<double> (prop.value));

                if (v < d.min - 1.0e-4f || v > d.max + 1.0e-4f) { error = "value out of range for " + d.id; return false; }
                out.values[static_cast<size_t> (d.index)] = juce::jlimit (d.min, d.max, v);
            }
        }

        out.macros = MacroTable::defaults();
        if (const auto* full = root.getProperty ("macroTable", juce::var()).getArray())
        {
            out.macros = {};
            for (const auto& e : *full)
                if (const auto* a = e.getArray(); a != nullptr && a->size() >= 3)
                {
                    const int macro = MacroTable::macroFromId ((*a)[0].toString());
                    const int target = params::indexOf ((*a)[1].toString());
                    if (macro < 0 || target < 0) continue;
                    out.macros.set (macro, target, static_cast<float> (static_cast<double> ((*a)[2])), a->size() > 3 ? static_cast<float> (static_cast<double> ((*a)[3])) : 1.f);
                }
        }
        if (auto* mobj = root.getProperty ("macros", juce::var()).getDynamicObject())
        {
            for (const auto& m : mobj->getProperties())
            {
                const int macro = MacroTable::macroFromId (m.name.toString());
                if (macro < 0) { error = "unknown macro '" + m.name.toString() + "'"; return false; }
                if (auto* tobj = m.value.getDynamicObject())
                    for (const auto& t : tobj->getProperties())
                    {
                        const int target = params::indexOf (t.name.toString());
                        if (target < 0) { error = "unknown macro target '" + t.name.toString() + "'"; return false; }
                        const auto* arr = t.value.getArray();
                        const float depth = arr != nullptr && arr->size() > 0 ? static_cast<float> (static_cast<double> ((*arr)[0])) : static_cast<float> (static_cast<double> (t.value));
                        const float curve = arr != nullptr && arr->size() > 1 ? static_cast<float> (static_cast<double> ((*arr)[1])) : 1.f;
                        out.macros.set (macro, target, depth, curve);
                    }
            }
        }
        return true;
    }

    juce::String PresetLibrary::toJson (const Preset& p)
    {
        auto root = std::make_unique<juce::DynamicObject>();
        root->setProperty ("name", p.name);
        root->setProperty ("category", p.category);
        auto prm = std::make_unique<juce::DynamicObject>();
        for (const auto& d : params::defs())
        {
            const float v = p.values[static_cast<size_t> (d.index)];
            if (d.kind == params::Kind::Choice) prm->setProperty (d.id, params::choicesFor (d.index)[juce::roundToInt (v)]);
            else prm->setProperty (d.id, juce::roundToInt (v * 10000.f) / 10000.0);
        }
        root->setProperty ("params", prm.release());
        juce::Array<juce::var> table;
        for (int i = 0; i < p.macros.count; ++i)
        {
            const auto& e = p.macros.entries[static_cast<size_t> (i)];
            table.add (juce::Array<juce::var> { MacroTable::macroId (e.macro), params::def (e.target).id, e.depth, e.curve });
        }
        root->setProperty ("macroTable", table);
        return juce::JSON::toString (juce::var (root.release()), false);
    }

    const juce::Array<Preset>& PresetLibrary::factory()
    {
        static const juce::Array<Preset> list = []
        {
            juce::Array<Preset> l;
            for (int i = 0; i < NightPresets::namedResourceListSize; ++i)
            {
                int size = 0;
                const char* data = NightPresets::getNamedResource (NightPresets::namedResourceList[i], size);
                if (data == nullptr) continue;
                Preset p;
                juce::String err;
                if (parse (juce::String::fromUTF8 (data, size), p, err))
                {
                    p.file = NightPresets::getNamedResourceOriginalFilename (NightPresets::namedResourceList[i]);
                    l.add (p);
                }
                else
                {
                    DBG ("Preset error in " << NightPresets::namedResourceList[i] << ": " << err);
                    jassertfalse;
                }
            }
            std::sort (l.begin(), l.end(), [] (const Preset& a, const Preset& b)
            {
                const int ca = categories().indexOf (a.category), cb = categories().indexOf (b.category);
                if (ca != cb) return ca < cb;
                return a.file.compareNatural (b.file) < 0;
            });
            return l;
        }();
        return list;
    }

    int PresetLibrary::indexOf (const juce::String& name)
    {
        const auto& l = factory();
        for (int i = 0; i < l.size(); ++i)
            if (l.getReference (i).name.equalsIgnoreCase (name)) return i;
        return -1;
    }

    //==============================================================================
    juce::File PresetLibrary::userRoot()
    {
        if (testRoot() != juce::File()) return testRoot();
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("AYJAX").getChildFile ("Night").getChildFile ("Presets");
    }

    void PresetLibrary::setUserRootForTests (const juce::File& f) { testRoot() = f; }

    juce::String PresetLibrary::sanitise (const juce::String& name)
    {
        return name.trim().removeCharacters ("\\/:*?\"<>|").substring (0, 40).trim();
    }

    juce::Array<PresetRef> PresetLibrary::all()
    {
        juce::Array<PresetRef> out;
        const auto& f = factory();
        for (int i = 0; i < f.size(); ++i)
            out.add ({ f.getReference (i).name, f.getReference (i).category, true, i, {} });

        for (const auto& cat : categories())
        {
            const auto dir = userRoot().getChildFile (cat);
            if (! dir.isDirectory()) continue;
            auto files = dir.findChildFiles (juce::File::findFiles, false, "*.json");
            files.sort();
            for (const auto& file : files)
            {
                Preset check;
                juce::String err;
                if (file.getSize() < 256 * 1024 && parse (file.loadFileAsString(), check, err))      // kaputte Dateien überspringen
                    out.add ({ file.getFileNameWithoutExtension(), cat, false, -1, file });
            }
        }
        std::stable_sort (out.begin(), out.end(), [] (const PresetRef& a, const PresetRef& b)
        {
            return categories().indexOf (a.category) < categories().indexOf (b.category);
        });
        return out;
    }

    bool PresetLibrary::load (const PresetRef& r, Preset& out)
    {
        if (r.factory)
        {
            if (! juce::isPositiveAndBelow (r.index, factory().size())) return false;
            out = factory().getReference (r.index);
            return true;
        }
        juce::String err;
        if (! parse (r.file.loadFileAsString(), out, err)) return false;
        out.name = r.name;
        out.category = r.category;
        return true;
    }

    juce::String PresetLibrary::save (const Preset& p, bool overwrite, juce::File* written)
    {
        const auto name = sanitise (p.name);
        if (name.isEmpty()) return "Please enter a name.";
        if (! categories().contains (p.category)) return "Unknown category.";
        if (indexOf (name) >= 0) return "A factory preset already has this name.";
        const auto dir = userRoot().getChildFile (p.category);
        if (! dir.createDirectory()) return "Could not create the preset folder.";
        const auto file = dir.getChildFile (name + ".json");
        if (file.existsAsFile() && ! overwrite) return "exists";
        auto copy = p;
        copy.name = name;
        if (! file.replaceWithText (toJson (copy))) return "Could not write the preset file.";
        if (written != nullptr) *written = file;
        return {};
    }

    juce::String PresetLibrary::rename (const PresetRef& r, const juce::String& newName)
    {
        if (r.factory) return "Factory presets cannot be renamed.";
        const auto name = sanitise (newName);
        if (name.isEmpty()) return "Please enter a name.";
        if (indexOf (name) >= 0) return "A factory preset already has this name.";
        const auto target = r.file.getSiblingFile (name + ".json");
        if (target.existsAsFile()) return "A preset with this name already exists.";
        Preset p;
        if (! load (r, p)) return "Could not read the preset.";
        p.name = name;
        if (! target.replaceWithText (toJson (p))) return "Could not write the preset file.";
        const bool fav = isFavorite (r.key());
        r.file.deleteFile();
        if (fav) { setFavorite (r.key(), false); setFavorite ("user:" + target.getFullPathName(), true); }
        return {};
    }

    juce::String PresetLibrary::remove (const PresetRef& r)
    {
        if (r.factory) return "Factory presets cannot be deleted.";
        setFavorite (r.key(), false);
        return r.file.deleteFile() ? juce::String() : juce::String ("Could not delete the preset file.");
    }

    bool PresetLibrary::isFavorite (const juce::String& key)
    {
        juce::StringArray lines;
        lines.addLines (favFile().loadFileAsString());
        return lines.contains (key);
    }

    void PresetLibrary::setFavorite (const juce::String& key, bool on)
    {
        juce::StringArray lines;
        lines.addLines (favFile().loadFileAsString());
        lines.removeEmptyStrings();
        lines.removeString (key);
        if (on) lines.add (key);
        favFile().getParentDirectory().createDirectory();
        favFile().replaceWithText (lines.joinIntoString ("\n"));
    }
}
