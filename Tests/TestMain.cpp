// AYJAX NIGHT - Test-Programm (läuft ohne Oberfläche; Bildschirmfotos nur mit --shots)
//
//   NightTests                      alle Tests (MIDI/Stimmen, Stimmung, Aliasing, Zufall, Puffer/Raten, Zustand, Layer, Effekte/LFOs,
//                                   Spielhilfen/MIDI Learn, neue Engines, Presets, Rechenzeit)
//   NightTests --render DIR         zusätzlich Hörproben aller Werkspresets (WAV) nach DIR, mit Makro-Spannen
//   NightTests --render-main DIR    nur die Hörproben ohne Makro-Spannen
//   NightTests --only-render ...    nur rendern, keine Tests
//   NightTests --shots DIR          Bildschirmfotos der Oberfläche nach DIR (braucht ein Display, z. B. xvfb-run)
//   NightTests --quick              ohne Rechenzeit-Test
//   NightTests --levels             Lautheit jedes Presets (zum Abgleichen der Preset-Pegel)
//   NightTests --verbose            auch bestandene Prüfungen mit Messwerten ausgeben
//   NightTests --profile NAME       Rechenzeit eines Presets nach Stimmenzahl (--voices 0,1,8,16)
//   NightTests --similarity [FILE] nur die Ähnlichkeits-Prüfung (mit gedrehten Fassungen), Bericht nach FILE
//   NightTests --idea              nur die IDEA-Tests (Musik-Kern, Sequencer, Sitzung, MIDI, Vorschau)
//   NightTests --idea-report [FILE] IDEA-Bericht (2.000 Ideen je Stil und Skala) nach Docs/IDEA_REPORT.md
//   NightTests --quality [FILE]    Klangqualitaet aller Presets (Tabelle)
//   NightTests --sim-pairs "A|B" ..  Klang-Abstand einzelner Preset-Paare
//   NightTests --debug-note E N     ein sauberer Ton (Engine E, Note N) nach /tmp/dbg.wav (--sr RATE)
//
// Rückgabewert 0 = alles grün.

#include "TestUtil.h"

namespace test
{
    float loudnessLUFS (const juce::AudioBuffer<float>& b)
    {
        // K-Filter für 48 kHz (ITU-R BS.1770-4): Hochton-Shelf + Hochpass
        const double sb0 = 1.53512485958697, sb1 = -2.69169618940638, sb2 = 1.19839281085285, sa1 = -1.69065929318241, sa2 = 0.73248077421585;
        const double hb0 = 1.0, hb1 = -2.0, hb2 = 1.0, ha1 = -1.99004745483398, ha2 = 0.99007225036621;
        const int n = b.getNumSamples();
        std::vector<double> power (static_cast<size_t> (n), 0.0);
        for (int c = 0; c < b.getNumChannels(); ++c)
        {
            double x1 = 0, x2 = 0, y1 = 0, y2 = 0, z1 = 0, z2 = 0, w1 = 0, w2 = 0;
            for (int i = 0; i < n; ++i)
            {
                const double x = b.getSample (c, i);
                const double y = sb0 * x + sb1 * x1 + sb2 * x2 - sa1 * y1 - sa2 * y2;
                x2 = x1; x1 = x; y2 = y1; y1 = y;
                const double z = hb0 * y + hb1 * z1 + hb2 * z2 - ha1 * w1 - ha2 * w2;
                z2 = z1; z1 = y; w2 = w1; w1 = z;
                power[static_cast<size_t> (i)] += z * z;
            }
        }
        const int blockLen = 19200, hop = 4800;       // 400 ms, 75 % Überlappung
        std::vector<double> blocks;
        for (int s = 0; s + blockLen <= n; s += hop)
        {
            double sum = 0.0;
            for (int i = s; i < s + blockLen; ++i) sum += power[static_cast<size_t> (i)];
            blocks.push_back (sum / blockLen);
        }
        auto lufs = [] (double ms) { return -0.691 + 10.0 * std::log10 (std::max (ms, 1e-20)); };
        double sum = 0.0; int cnt = 0;
        for (double v : blocks) if (lufs (v) > -70.0) { sum += v; ++cnt; }
        if (cnt == 0) return -120.f;
        const double rel = lufs (sum / cnt) - 10.0;
        sum = 0.0; cnt = 0;
        for (double v : blocks) if (lufs (v) > -70.0 && lufs (v) > rel) { sum += v; ++cnt; }
        return cnt == 0 ? -120.f : static_cast<float> (lufs (sum / cnt));
    }

    std::vector<Ev> darkPhrase (double sr, double& lengthSeconds)
    {
        // f-Moll, 140 BPM, 4 Takte. Melodie in Sechzehnteln (Start, Länge, Note, Anschlag), dazu ein tiefer Ton pro Takt.
        const double bpm = 140.0, s16 = 60.0 / bpm / 4.0;
        struct N { int step, len, note; float vel; };
        const N melody[] = {
            { 0, 3, 72, 0.86f }, { 3, 3, 68, 0.70f }, { 6, 4, 65, 0.78f }, { 10, 2, 67, 0.60f }, { 12, 4, 68, 0.74f },
            { 16, 3, 72, 0.84f }, { 19, 3, 68, 0.68f }, { 22, 4, 65, 0.76f }, { 26, 6, 63, 0.70f },
            { 32, 3, 73, 0.88f }, { 35, 3, 72, 0.72f }, { 38, 4, 68, 0.78f }, { 42, 2, 70, 0.62f }, { 44, 4, 72, 0.76f },
            { 48, 3, 68, 0.82f }, { 51, 3, 67, 0.70f }, { 54, 10, 65, 0.80f } };
        const N bass[] = { { 0, 16, 53, 0.62f }, { 16, 16, 49, 0.60f }, { 32, 16, 46, 0.62f }, { 48, 16, 48, 0.64f } };   // F3, Db3, Bb2, C3

        std::vector<Ev> ev;
        for (const auto& m : melody) { ev.push_back (on (sr, m.step * s16, m.note, m.vel)); ev.push_back (off (sr, (m.step + m.len) * s16 - 0.02, m.note)); }
        for (const auto& m : bass)   { ev.push_back (on (sr, m.step * s16 + 0.004, m.note, m.vel)); ev.push_back (off (sr, (m.step + m.len) * s16 - 0.03, m.note)); }
        lengthSeconds = 64 * s16;
        return ev;
    }

    std::vector<Ev> chordPhrase (double sr, double& lengthSeconds)
    {
        // f-Moll, 140 BPM, 4 Takte: ein Akkord pro Takt (Fm, Db, Bbm, C), oben eine langsame Linie
        const double bar = 4.0 * 60.0 / 140.0;
        const int chords[4][3] = { { 53, 56, 60 }, { 49, 53, 56 }, { 46, 49, 53 }, { 48, 52, 55 } };
        const int top[4] = { 72, 68, 70, 67 };
        std::vector<Ev> ev;
        for (int b = 0; b < 4; ++b)
        {
            for (int k = 0; k < 3; ++k)
            {
                ev.push_back (on (sr, b * bar + 0.004 * k, chords[b][k], 0.72f));
                ev.push_back (off (sr, (b + 1) * bar - 0.03, chords[b][k]));
            }
            ev.push_back (on (sr, b * bar + bar * 0.5, top[b], 0.66f));
            ev.push_back (off (sr, (b + 1) * bar - 0.05, top[b]));
        }
        lengthSeconds = 4 * bar;
        return ev;
    }

    std::vector<Ev> leadPhrase (double sr, double& lengthSeconds)
    {
        // die Melodie aus darkPhrase ohne Bass (einstimmig), mit zwei gebundenen Übergängen für das Glide
        auto ev = darkPhrase (sr, lengthSeconds);
        std::vector<Ev> out;
        for (auto& e : ev)
            if (e.msg.getNoteNumber() >= 60) out.push_back (e);
        for (auto& e : out)                         // Note-Off nach Takt 1 und 3 etwas später -> Legato
            if (e.msg.isNoteOff() && (std::abs (e.sample - static_cast<int> (16 * 60.0 / 140.0 / 4.0 * sr - 0.02 * sr)) < 10
                                      || std::abs (e.sample - static_cast<int> (48 * 60.0 / 140.0 / 4.0 * sr - 0.02 * sr)) < 10))
                e.sample += static_cast<int> (0.06 * sr);
        return out;
    }

    bool slowCategory (const juce::String& category) { return category == "Pads" || category == "Air" || category == "Textures"; }

    std::vector<Ev> phraseFor (const ayx::Preset& p, double sr, double& lengthSeconds)
    {
        if (slowCategory (p.category)) return chordPhrase (sr, lengthSeconds);
        if (p.category == "Bass")
        {
            // die Basslinie aus darkPhrase (einstimmig, tief)
            auto ev = darkPhrase (sr, lengthSeconds);
            std::vector<Ev> out;
            for (auto& e : ev) if (e.msg.getNoteNumber() < 60) out.push_back (e);
            return out;
        }
        if (p.category == "Leads" || p.values[static_cast<size_t> (ayx::params::PolyMode)] > 0.5f) return leadPhrase (sr, lengthSeconds);
        return darkPhrase (sr, lengthSeconds);
    }

    bool writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double sr)
    {
        f.getParentDirectory().createDirectory();
        f.deleteFile();
        juce::WavAudioFormat wav;
        auto stream = f.createOutputStream();
        if (stream == nullptr) return false;
        std::unique_ptr<juce::OutputStream> os (stream.release());
        auto writer = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (b.getNumChannels()).withBitsPerSample (24));
        if (writer == nullptr) return false;
        return writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::StringArray args;
    for (int i = 1; i < argc; ++i) args.add (argv[i]);

    test::Ctx ctx;
    ctx.verbose = args.contains ("--verbose");
    const auto value = [&args] (const juce::String& key) { const int i = args.indexOf (key); return i >= 0 && i + 1 < args.size() ? args[i + 1] : juce::String(); };

    if (args.contains ("--levels"))
    {
        const double sr = 48000.0;
        const auto& list = ayx::PresetLibrary::factory();
        for (int i = 0; i < list.size(); ++i)
        {
            double len = 0.0;
            const auto phrase = test::phraseFor (list.getReference (i), sr, len);
            auto p = test::makeProc (sr, 512);
            p->applyFactoryPreset (i);
            const auto b = test::render (*p, phrase, sr, len + 3.0, 512);
            std::printf ("%-20s %-8s  %6.1f LUFS  peak %6.1f dBFS  (level %+.1f dB)\n", list.getReference (i).name.toRawUTF8(),
                         list.getReference (i).category.toRawUTF8(), static_cast<double> (test::loudnessLUFS (b)), static_cast<double> (test::dB (test::peak (b))),
                         static_cast<double> (list.getReference (i).values[ayx::params::ALevel]));
        }
        return 0;
    }

    if (args.contains ("--debug-note"))
    {
        // --debug-note ENGINE NOTE: ein Ton, sauber (ohne Effekte), nach /tmp/dbg.wav
        const int engine = value ("--debug-note").getIntValue();
        const int note = args[args.indexOf ("--debug-note") + 2].getIntValue();
        const double dsr = args.contains ("--sr") ? value ("--sr").getDoubleValue() : 48000.0;
        auto p = test::makeProc (dsr, 512);
        p->setMacroTable (ayx::MacroTable {});
        for (const auto& d : ayx::params::defs()) test::set (*p, d.index, d.def);
        test::set (*p, ayx::params::AEngine, static_cast<float> (engine));
        test::set (*p, ayx::params::TapeOn, 0.f); test::set (*p, ayx::params::RevOn, 0.f);
        test::set (*p, ayx::params::DriftPitch, 0.f); test::set (*p, ayx::params::DriftPan, 0.f); test::set (*p, ayx::params::DriftCutoff, 0.f);
        test::set (*p, ayx::params::ACutoff, 20000.f); test::set (*p, ayx::params::AFenvAmt, 0.f);
        test::set (*p, ayx::params::APluckDecay, 15.f); test::set (*p, ayx::params::APluckDamp, 30.f);
        const float dvel = args.contains ("--vel") ? value ("--vel").getFloatValue() : 0.8f;
        for (int k = args.indexOf ("--param"); k >= 0 && k + 2 < args.size(); k = args.indexOf ("--param", false, k + 1))
            test::set (*p, ayx::params::indexOf (args[k + 1]), args[k + 2].getFloatValue());
        auto b = test::render (*p, { test::on (dsr, 0.0, note, dvel) }, dsr, 3.0, 512);
        test::writeWav (juce::File (args.contains ("--out") ? value ("--out") : juce::String ("/tmp/dbg.wav")), b, dsr);
        return 0;
    }

    if (args.contains ("--profile"))
    {
        // Rechenzeit nach Stimmenzahl (0 = nur Effekte), Preset aus --profile NAME
        const juce::StringArray vlist = juce::StringArray::fromTokens (args.contains ("--voices") ? value ("--voices") : juce::String ("0,1,8,16"), ",", "");
        for (auto& vs : vlist)
            for (int fx : (args.contains ("--fx0") ? std::vector<int> { 0 } : std::vector<int> { 1, 0 }))
            {
                const int voices = vs.getIntValue();
                auto p = test::makeProc (48000.0, 512);
                test::usePreset (*p, value ("--profile"));
                if (fx == 0) { test::set (*p, ayx::params::TapeOn, 0.f); test::set (*p, ayx::params::RevOn, 0.f); }
                juce::AudioBuffer<float> b (2, 512);
                juce::MidiBuffer midi;
                double total = 0.0; int counted = 0;
                for (int r = 0; r < 1500; ++r)
                {
                    midi.clear();
                    if (r % 40 == 0) for (int v = 0; v < voices; ++v) midi.addEvent (juce::MidiMessage::noteOn (1, 40 + v * 3, 0.8f), v);
                    const auto t0 = juce::Time::getHighResolutionTicks();
                    p->processBlock (b, midi);
                    if (r >= 100) { total += juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0); ++counted; }
                }
                std::printf ("voices %2d fx %d: %.2f %%  (active at end %d)\n", voices, fx, 100.0 * total / counted / (512.0 / 48000.0), p->synth.activeVoices());
            }
        return 0;
    }

    if (const int i = args.indexOf ("--similarity"); i >= 0)
    {
        const juce::String f = i + 1 < args.size() && ! args[i + 1].startsWith ("--") ? args[i + 1] : juce::String();
        test::similarityTests (ctx, ! args.contains ("--no-variants"), f.isEmpty() ? juce::File() : juce::File::getCurrentWorkingDirectory().getChildFile (f), 0.f);
        std::printf ("\n%d checks, %d failed\n", ctx.checks, ctx.failures);
        for (auto& fl : ctx.failed) std::printf ("  - %s\n", fl.toRawUTF8());
        return ctx.failures == 0 ? 0 : 1;
    }
    if (const int i = args.indexOf ("--source-similarity"); i >= 0)
    {
        const juce::String f = i + 1 < args.size() && ! args[i + 1].startsWith ("--") ? args[i + 1] : juce::String();
        test::sourceSimilarityTests (ctx, ! args.contains ("--no-variants"), f.isEmpty() ? juce::File() : juce::File::getCurrentWorkingDirectory().getChildFile (f), 0.f);
        std::printf ("\n%d checks, %d failed\n", ctx.checks, ctx.failures);
        for (auto& fl : ctx.failed) std::printf ("  - %s\n", fl.toRawUTF8());
        return ctx.failures == 0 ? 0 : 1;
    }
    if (const int i = args.indexOf ("--idea-report"); i >= 0)
    {
        const juce::String f = i + 1 < args.size() && ! args[i + 1].startsWith ("--") ? args[i + 1] : juce::String ("Docs/IDEA_REPORT.md");
        test::ideaReport (juce::File::getCurrentWorkingDirectory().getChildFile (f));
        return 0;
    }
    if (args.contains ("--idea"))
    {
        test::ideaTests (ctx);
        test::ideaPlayTests (ctx);
        std::printf ("\n%d checks, %d failed\n", ctx.checks, ctx.failures);
        for (auto& fl : ctx.failed) std::printf ("  - %s\n", fl.toRawUTF8());
        return ctx.failures == 0 ? 0 : 1;
    }
    if (const int i = args.indexOf ("--quality"); i >= 0)
    {
        // Klangqualität aller Presets, Tabelle nach FILE (oder Bildschirm)
        const juce::String f = i + 1 < args.size() && ! args[i + 1].startsWith ("--") ? args[i + 1] : juce::String();
        ctx.verbose = ctx.verbose || f.isEmpty();
        test::qualityTests (ctx, f.isEmpty() ? juce::File() : juce::File::getCurrentWorkingDirectory().getChildFile (f));
        std::printf ("\n%d checks, %d failed\n", ctx.checks, ctx.failures);
        for (auto& fl : ctx.failed) std::printf ("  - %s\n", fl.toRawUTF8());
        return ctx.failures == 0 ? 0 : 1;
    }
    if (args.contains ("--source-levels")) { test::sourceLevels(); return 0; }
    if (const int i = args.indexOf ("--render-json"); i >= 0 && i + 1 < args.size())
    {
        // Preset-Datei mit einem Akkord rendern (Vergleich mit Referenzen):
        // --render-json F.json --notes 38,57,65,74 [--vel 0.8] [--hold 2] [--seconds 3.5] [--out x.wav] [--sr 44100]
        auto opt = [&] (const char* k, const char* d) { const int j = args.indexOf (k); return j >= 0 && j + 1 < args.size() ? args[j + 1] : juce::String (d); };
        ayx::Preset pr;
        juce::String err;
        if (! ayx::PresetLibrary::parse (juce::File::getCurrentWorkingDirectory().getChildFile (args[i + 1]).loadFileAsString(), pr, err))
        { std::printf ("Fehler: %s\n", err.toRawUTF8()); return 1; }
        const double rsr = opt ("--sr", "44100").getDoubleValue();
        auto p = test::makeProc (rsr, 512);
        p->applyPreset (pr, "render");
        test::set (*p, ayx::params::Humanize, 0.f);
        juce::StringArray ns; ns.addTokens (opt ("--notes", "38,57,65,74"), ",", "");
        const float vel = opt ("--vel", "0.8").getFloatValue();
        const double hold = opt ("--hold", "2").getDoubleValue();
        std::vector<test::Ev> ev;
        for (auto& n : ns) { ev.push_back (test::on (rsr, 0.0, n.getIntValue(), vel)); ev.push_back (test::off (rsr, hold, n.getIntValue())); }
        auto b = test::render (*p, ev, rsr, opt ("--seconds", "3.5").getDoubleValue(), 512);
        test::writeWav (juce::File::getCurrentWorkingDirectory().getChildFile (opt ("--out", "render.wav")), b, rsr);
        return 0;
    }
    if (const int i = args.indexOf ("--render-line"); i >= 0 && i + 2 < args.size())
    {
        // Eine ganze Spur mit einem Preset rendern (Loops, Demos):
        // --render-line Preset.json Noten.txt --bpm 140 --seconds 30 --out x.wav [--sr 48000]
        // Noten.txt je Zeile: "Schlag Länge Note Anschlag(0..1)" oder "cc Schlag Nummer Wert"
        auto opt = [&] (const char* k, const char* d) { const int j = args.indexOf (k); return j >= 0 && j + 1 < args.size() ? args[j + 1] : juce::String (d); };
        const auto cwd = juce::File::getCurrentWorkingDirectory();
        ayx::Preset pr;
        juce::String err;
        if (! ayx::PresetLibrary::parse (cwd.getChildFile (args[i + 1]).loadFileAsString(), pr, err)) { std::printf ("Fehler: %s\n", err.toRawUTF8()); return 1; }
        const double rsr = opt ("--sr", "48000").getDoubleValue(), bpm = opt ("--bpm", "140").getDoubleValue();
        auto p = test::makeProc (rsr, 512);
        p->applyPreset (pr, "render");
        test::set (*p, ayx::params::Humanize, 0.f);
        test::set (*p, ayx::params::Bpm, static_cast<float> (bpm));
        juce::StringArray lines;
        lines.addLines (cwd.getChildFile (args[i + 2]).loadFileAsString());
        std::vector<test::Ev> ev;
        for (const auto& ln : lines)
        {
            juce::StringArray t;
            t.addTokens (ln.trim(), " ", "");
            if (t.size() < 4) continue;
            if (t[0] == "cc") { ev.push_back (test::cc (rsr, t[1].getDoubleValue() * 60.0 / bpm, t[2].getIntValue(), t[3].getIntValue())); continue; }
            const double a = t[0].getDoubleValue() * 60.0 / bpm, len = t[1].getDoubleValue() * 60.0 / bpm;
            ev.push_back (test::on (rsr, a, t[2].getIntValue(), t[3].getFloatValue()));
            ev.push_back (test::off (rsr, a + len, t[2].getIntValue()));
        }
        const auto b = test::render (*p, ev, rsr, opt ("--seconds", "10").getDoubleValue(), 512);
        test::writeWav (cwd.getChildFile (opt ("--out", "line.wav")), b, rsr);
        std::printf ("Spitze %.1f dB\n", static_cast<double> (test::dB (test::peak (b))));
        return 0;
    }
    if (const int i = args.indexOf ("--sim-pairs"); i >= 0)
    {
        juce::StringArray pairs;
        for (int k = i + 1; k < args.size(); ++k) pairs.add (args[k]);
        test::similarityPairs (pairs);
        return 0;
    }
    if (const int i = args.indexOf ("--engine-demo"); i >= 0) { test::engineDemos (ctx, juce::File::getCurrentWorkingDirectory().getChildFile (args[i + 1])); std::printf ("\n%d checks, %d failed\n", ctx.checks, ctx.failures); return ctx.failures == 0 ? 0 : 1; }
    if (args.contains ("--shots"))
    {
        test::shotTests (ctx, juce::File (value ("--shots")));
    }
    else
    {
        if (! args.contains ("--only-render"))
        {
            test::voiceTests (ctx);
            test::tuningTests (ctx);
            test::aliasingTests (ctx);
            test::fuzzTests (ctx);
            test::blockAndRateTests (ctx);
            test::stateTests (ctx);
            test::stateV2Tests (ctx);
            test::layerTests (ctx);
            test::fxTests (ctx);
            test::playTests (ctx);
            test::presetTests (ctx);
            test::v2Tests (ctx);
            test::v3Tests (ctx);
            test::v4Tests (ctx);
            test::qualityTests (ctx, juce::File());
            test::bodyTests (ctx);
            test::ideaTests (ctx);
            test::ideaPlayTests (ctx);
            test::similarityTests (ctx, ! args.contains ("--quick"), juce::File(), 0.5f);
            test::sourceSimilarityTests (ctx, ! args.contains ("--quick"), juce::File(), 0.5f);
            if (! args.contains ("--quick")) test::cpuTests (ctx);
        }
        if (args.contains ("--render")) test::renderHoerproben (ctx, juce::File (value ("--render")), true);
        if (args.contains ("--render-main")) test::renderHoerproben (ctx, juce::File (value ("--render-main")), false);
    }

    std::printf ("\n%d checks, %d failed\n", ctx.checks, ctx.failures);
    for (auto& f : ctx.failed) std::printf ("  - %s\n", f.toRawUTF8());
    return ctx.failures == 0 ? 0 : 1;
}
