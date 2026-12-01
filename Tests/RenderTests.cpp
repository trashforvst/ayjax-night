#include "TestUtil.h"

using namespace ayx;
using namespace ayx::params;

namespace test
{
    namespace
    {
        // Aussetzer: jeder Notenanschlag muss hörbar sein (60 ms nach dem Anschlag > -45 dBFS;
        // bei Flächen mit langsamem Einschwingen 0.5 bis 1 s nach dem Anschlag)
        int countDropouts (const juce::AudioBuffer<float>& b, double sr, const std::vector<Ev>& phrase, bool slow)
        {
            int drops = 0;
            const int start = slow ? static_cast<int> (0.5 * sr) : 0, len = static_cast<int> ((slow ? 0.5 : 0.06) * sr);
            for (const auto& e : phrase)
                if (e.msg.isNoteOn() && e.sample + start + len <= b.getNumSamples() && dB (rms (b, e.sample + start, len)) < -45.f) ++drops;
            return drops;
        }
    }

    void renderHoerproben (Ctx& ctx, const juce::File& dir, bool macros)
    {
        ctx.begin ("Hoerproben -> " + dir.getFullPathName());
        dir.createDirectory();
        const double sr = 48000.0;
        const auto& list = PresetLibrary::factory();

        juce::String report;
        report << "Hoerproben AYJAX NIGHT - 48 kHz / 24 bit, 4 Takte f-Moll, 140 BPM (+5 s Ausklang, SPACE max +14 s)\n";
        report << "Keys, Vox, Bells, Plucks, Layers, Future: Melodie mit Bass. Pads, Air, Textures: Akkorde (Fm Db Bbm C) mit Oberstimme. Leads und Mono-Presets: Melodie einstimmig.\n";
        report << "Datei                                         Lautheit   Spitze   Ende(letzte 0.25 s)\n";

        std::vector<float> mainLoudness;
        juce::StringArray mainNames;
        std::map<juce::String, int> perCat;

        for (int i = 0; i < list.size(); ++i)
        {
            const auto& pr = list.getReference (i);
            const int nr = ++perCat[pr.category];
            double len = 0.0;
            const auto phrase = phraseFor (pr, sr, len);
            const bool slow = slowCategory (pr.category);
            const juce::String base = juce::String (nr).paddedLeft ('0', 2) + "_" + pr.name.replace (" ", "_");
            auto folder = dir.getChildFile (pr.category);

            struct Variant { juce::String tag; int macro; float value; };
            std::vector<Variant> variants { { "", -1, 0.f } };
            if (macros)
                for (int m = 0; m < 4; ++m)
                    for (float v : { 0.f, 100.f })
                        variants.push_back ({ juce::String ("_") + def (Mood + m).label + (v < 50.f ? "_min" : "_max"), m, v });

            for (const auto& v : variants)
            {
                auto p = makeProc (sr, 512);
                p->applyFactoryPreset (i);
                if (v.macro >= 0) set (*p, Mood + v.macro, v.value);
                // großer Raum braucht mehr Zeit zum Ausklingen
                const double tail = (v.macro == MacroSpace && v.value > 50.f) ? 14.0 : 5.0;
                auto b = render (*p, phrase, sr, len + tail, 512);

                const auto f = folder.getChildFile (base + v.tag + ".wav");
                const bool ok = writeWav (f, b, sr);
                const float lufs = loudnessLUFS (b), pk = dB (peak (b));
                const float end = dB (peak (b, b.getNumSamples() - static_cast<int> (0.25 * sr)));
                const int drops = countDropouts (b, sr, phrase, slow);

                ctx.check (ok, "geschrieben: " + pr.category + "/" + f.getFileName());
                ctx.check (allFinite (b), f.getFileName() + ": keine NaN/Inf");
                ctx.check (pk < -0.1f, f.getFileName() + ": Spitze " + juce::String (pk, 1) + " dBFS (keine Uebersteuerung)");
                ctx.check (lufs > -30.f, f.getFileName() + ": nicht zu leise (" + juce::String (lufs, 1) + " LUFS)");
                ctx.check (drops == 0, f.getFileName() + ": keine Aussetzer in der Melodie (" + juce::String (drops) + ")");
                ctx.check (end < pk - 25.f, f.getFileName() + ": klingt am Ende aus (" + juce::String (end, 1) + " dBFS)");

                report << (pr.category + "/" + f.getFileName()).paddedRight (' ', 46) << juce::String (lufs, 1).paddedLeft (' ', 6) << " LUFS"
                       << juce::String (pk, 1).paddedLeft (' ', 7) << " dBFS" << juce::String (end, 1).paddedLeft (' ', 8) << " dBFS\n";
                if (v.macro < 0) { mainLoudness.push_back (lufs); mainNames.add (pr.name); }
            }
            ctx.info (pr.category + "/" + base + ": " + juce::String (mainLoudness.back(), 1) + " LUFS");
        }

        // Pegel-Abgleich der Presets untereinander
        if (! mainLoudness.empty())
        {
            auto sorted = mainLoudness;
            std::sort (sorted.begin(), sorted.end());
            const float median = sorted[sorted.size() / 2];
            float worst = 0.f;
            juce::String who;
            for (size_t i = 0; i < mainLoudness.size(); ++i)
                if (std::abs (mainLoudness[i] - median) > std::abs (worst)) { worst = mainLoudness[i] - median; who = mainNames[static_cast<int> (i)]; }
            ctx.check (std::abs (worst) <= 2.5f, "Preset-Lautheit abgeglichen: Median " + juce::String (median, 1) + " LUFS, groesste Abweichung "
                       + juce::String (worst, 1) + " LU (" + who + ")");
            report << "\nMedian der Presets: " << juce::String (median, 1) << " LUFS, groesste Abweichung " << juce::String (worst, 1) << " LU (" << who << ")\n";
        }
        dir.getChildFile ("Pegel.txt").replaceWithText (report);
    }
}
