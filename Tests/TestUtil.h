#pragma once

#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <vector>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"
#include "Params.h"
#include "presets/PresetLibrary.h"

// Hilfen für das Test-Programm: Processor bedienen, Noten schicken, messen, WAV schreiben.
namespace test
{
    struct Ctx
    {
        int checks = 0, failures = 0;
        juce::StringArray failed;
        juce::String section;
        bool verbose = false;           // --verbose: auch bestandene Prüfungen mit ihren Messwerten zeigen

        bool check (bool ok, const juce::String& what)
        {
            ++checks;
            if (ok && verbose) std::printf ("    ok    %s\n", what.toRawUTF8());
            if (! ok)
            {
                ++failures;
                failed.add (section + ": " + what);
                std::printf ("    FAIL  %s\n", what.toRawUTF8());
            }
            return ok;
        }
        void info (const juce::String& s) { std::printf ("    %s\n", s.toRawUTF8()); std::fflush (stdout); }
        void begin (const juce::String& s) { section = s; std::printf ("\n== %s\n", s.toRawUTF8()); std::fflush (stdout); }
    };

    inline float dB (float g) { return 20.f * std::log10 (std::max (g, 1.0e-12f)); }

    using Proc = AyjaxNightProcessor;

    inline std::unique_ptr<Proc> makeProc (double sr, int block, int outChannels = 2)
    {
        auto p = std::make_unique<Proc>();
        juce::AudioProcessor::BusesLayout l;
        l.outputBuses.add (outChannels == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo());
        p->setBusesLayout (l);
        p->setRateAndBufferSizeDetails (sr, block);
        p->prepareToPlay (sr, block);
        return p;
    }

    inline void set (Proc& p, int index, float value) { p.setParamReal (index, value); }

    // ein MIDI-Ereignis zu einer Probe
    struct Ev { int sample; juce::MidiMessage msg; };

    inline Ev on (double sr, double sec, int note, float vel = 0.8f) { return { static_cast<int> (sec * sr), juce::MidiMessage::noteOn (1, note, vel) }; }
    inline Ev off (double sr, double sec, int note) { return { static_cast<int> (sec * sr), juce::MidiMessage::noteOff (1, note) }; }
    inline Ev cc (double sr, double sec, int ctl, int value) { return { static_cast<int> (sec * sr), juce::MidiMessage::controllerEvent (1, ctl, value) }; }
    inline Ev bend (double sr, double sec, int value) { return { static_cast<int> (sec * sr), juce::MidiMessage::pitchWheel (1, value) }; }

    // Rendert seconds Sekunden in Blöcken; Ereignisse werden probengenau in die Blöcke verteilt.
    // perBlock(startSample) wird vor jedem Block aufgerufen (z. B. Parameter ändern).
    inline juce::AudioBuffer<float> render (Proc& p, std::vector<Ev> events, double sr, double seconds, int block,
                                            const std::function<void (int)>& perBlock = {})
    {
        const int n = static_cast<int> (seconds * sr);
        const int chans = p.getTotalNumOutputChannels();
        juce::AudioBuffer<float> out (chans, n);
        out.clear();
        std::stable_sort (events.begin(), events.end(), [] (const Ev& a, const Ev& b) { return a.sample < b.sample; });
        size_t ei = 0;
        juce::MidiBuffer midi;
        for (int pos = 0; pos < n; pos += block)
        {
            const int len = std::min (block, n - pos);
            midi.clear();
            while (ei < events.size() && events[ei].sample < pos + len)
            {
                midi.addEvent (events[ei].msg, std::max (0, events[ei].sample - pos));
                ++ei;
            }
            if (perBlock) perBlock (pos);
            juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), chans, pos, len);
            p.processBlock (view, midi);
        }
        return out;
    }

    inline float peak (const juce::AudioBuffer<float>& b, int start = 0, int len = -1)
    {
        if (len < 0) len = b.getNumSamples() - start;
        len = std::max (0, std::min (len, b.getNumSamples() - start));
        float m = 0.f;
        for (int c = 0; c < b.getNumChannels(); ++c) m = std::max (m, b.getMagnitude (c, start, len));
        return m;
    }

    inline float rms (const juce::AudioBuffer<float>& b, int start = 0, int len = -1)
    {
        if (len < 0) len = b.getNumSamples() - start;
        double s = 0.0;
        for (int c = 0; c < b.getNumChannels(); ++c)
            for (int i = start; i < start + len; ++i) s += static_cast<double> (b.getSample (c, i)) * b.getSample (c, i);
        return static_cast<float> (std::sqrt (s / std::max (1, len * b.getNumChannels())));
    }

    inline bool allFinite (const juce::AudioBuffer<float>& b)
    {
        for (int c = 0; c < b.getNumChannels(); ++c)
        {
            const float* d = b.getReadPointer (c);
            for (int i = 0; i < b.getNumSamples(); ++i)
                if (! std::isfinite (d[i])) return false;
        }
        return true;
    }

    // Leistungsspektrum (Hann) eines Kanals (ch < 0: Mitte), Länge = nächste Zweierpotenz <= len
    inline std::vector<float> powerSpectrum (const juce::AudioBuffer<float>& b, int ch, int start, int len, int& fftSize)
    {
        int order = 1;
        while ((1 << (order + 1)) <= len && order < 18) ++order;
        fftSize = 1 << order;
        juce::dsp::FFT fft (order);
        std::vector<float> data (static_cast<size_t> (fftSize * 2), 0.f);
        for (int i = 0; i < fftSize; ++i)
        {
            const float w = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * static_cast<float> (i) / static_cast<float> (fftSize));
            float x = 0.f;
            if (ch < 0) { for (int c = 0; c < b.getNumChannels(); ++c) x += b.getSample (c, start + i); x /= static_cast<float> (b.getNumChannels()); }
            else x = b.getSample (ch, start + i);
            data[static_cast<size_t> (i)] = x * w;
        }
        fft.performFrequencyOnlyForwardTransform (data.data());
        std::vector<float> p (static_cast<size_t> (fftSize / 2));
        for (size_t i = 0; i < p.size(); ++i) p[i] = data[i] * data[i];
        return p;
    }

    // stärkste Spitze zwischen fLo und fHi, mit Parabel-Interpolation (log)
    inline float peakFrequency (const juce::AudioBuffer<float>& b, int ch, int start, int len, double sr, float fLo, float fHi)
    {
        int n = 0;
        const auto p = powerSpectrum (b, ch, start, len, n);
        const float binHz = static_cast<float> (sr) / static_cast<float> (n);
        const int lo = std::max (2, static_cast<int> (fLo / binHz)), hi = std::min (static_cast<int> (p.size()) - 2, static_cast<int> (fHi / binHz));
        int best = lo;
        for (int i = lo; i <= hi; ++i) if (p[static_cast<size_t> (i)] > p[static_cast<size_t> (best)]) best = i;
        const float a = std::log (p[static_cast<size_t> (best - 1)] + 1e-30f), m = std::log (p[static_cast<size_t> (best)] + 1e-30f), c = std::log (p[static_cast<size_t> (best + 1)] + 1e-30f);
        const float denom = a - 2.f * m + c;
        const float off = std::abs (denom) > 1e-12f ? 0.5f * (a - c) / denom : 0.f;
        return (static_cast<float> (best) + off) * binHz;
    }

    inline float cents (float f, float ref) { return 1200.f * std::log2 (f / ref); }

    // Lautheit nach ITU-R BS.1770 (K-Filter, Gating) in LUFS. Nur für 48 kHz (Koeffizienten der Norm).
    float loudnessLUFS (const juce::AudioBuffer<float>& b);

    // die selbst geschriebene Hörproben-Melodie (4 Takte f-Moll, 140 BPM): Ereignisse, Länge in Sekunden
    std::vector<Ev> darkPhrase (double sr, double& lengthSeconds);

    std::vector<Ev> chordPhrase (double sr, double& lengthSeconds);         // Pads, Air
    std::vector<Ev> leadPhrase (double sr, double& lengthSeconds);          // Leads (einstimmig)
    bool slowCategory (const juce::String& category);                      // Flächen: langsamer Einsatz
    std::vector<Ev> phraseFor (const ayx::Preset&, double sr, double& lengthSeconds);   // Melodie+Bass, Akkorde oder einstimmig
    bool writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double sr);

    // Preset mit Namen anwenden (Tests); false = nicht gefunden
    inline bool usePreset (Proc& p, const juce::String& name)
    {
        const int i = ayx::PresetLibrary::indexOf (name);
        if (i < 0) return false;
        p.applyFactoryPreset (i);
        return true;
    }

    // Tests
    void voiceTests (Ctx&);
    void tuningTests (Ctx&);
    void aliasingTests (Ctx&);
    void fuzzTests (Ctx&);
    void blockAndRateTests (Ctx&);
    void stateTests (Ctx&);
    void cpuTests (Ctx&);
    void layerTests (Ctx&);
    void fxTests (Ctx&);
    void playTests (Ctx&);
    void presetTests (Ctx&);
    void stateV2Tests (Ctx&);
    void v2Tests (Ctx&);
    void v3Tests (Ctx&);
    void v4Tests (Ctx&);
    void qualityTests (Ctx&, const juce::File& report);
    void ideaTests (Ctx&);
    void ideaReport (const juce::File& out);
    void ideaPlayTests (Ctx&);
    void bodyTests (Ctx&);
    void engineDemos (Ctx&, const juce::File&);
    void similarityTests (Ctx&, bool withVariants, const juce::File& report, float tolerance);
    void similarityPairs (const juce::StringArray& pairs);
    void sourceSimilarityTests (Ctx&, bool withVariants, const juce::File& report, float tolerance);
    void sourceLevels();
    void renderHoerproben (Ctx&, const juce::File& dir, bool macros);
    void shotTests (Ctx&, const juce::File& dir);
}
