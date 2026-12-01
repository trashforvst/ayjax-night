#pragma once

#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <vector>
#include <juce_dsp/juce_dsp.h>
#include "DspUtil.h"
#include "Oscillators.h"

// Bandbegrenzte Wellenformen (Säge, Rechteck) als Tabellen - eine pro halber Oktave.
// Jede Tabelle enthält nur Obertöne, die bei der höchsten Note ihres Bereichs unter 45 % der Abtastrate bleiben:
// so entstehen keine Spiegelfrequenzen, auch nicht bei hohen Tönen. Selbst berechnet (inverse FFT), keine fremden Daten.
// Die Tabellen werden pro Abtastrate einmal gebaut (außerhalb des Audio-Threads) und dann nur gelesen.
namespace ayx::dsp
{
    class WaveBank
    {
    public:
        static constexpr int tableSize = 4096;
        static constexpr int levels = 24;              // halbe Oktaven ab 16 Hz
        enum Shape { Saw = 0, Pulse = 1, NumShapes };

        // gemeinsame Tabellen für eine Abtastrate (thread-sicher gebaut, danach nur lesen)
        static std::shared_ptr<const WaveBank> get (double sampleRate)
        {
            static std::mutex m;
            static std::map<int, std::shared_ptr<const WaveBank>> cache;
            const std::lock_guard<std::mutex> lock (m);
            const int key = static_cast<int> (std::lround (sampleRate));
            auto& slot = cache[key];
            if (slot == nullptr) slot = std::shared_ptr<const WaveBank> (new WaveBank (static_cast<float> (sampleRate)));
            return slot;
        }

        // Tabelle für eine Frequenz wählen (einmal pro Abschnitt)
        int levelFor (float hz) const noexcept
        {
            const float l = 2.f * std::log2 (std::max (16.f, hz) / 16.f);
            return std::clamp (static_cast<int> (l), 0, levels - 1);
        }

        // Wert bei Phase (0..1), linear interpoliert
        inline float read (int shape, int level, float phase) const noexcept
        {
            const float* t = data[static_cast<size_t> (shape)][static_cast<size_t> (level)].data();
            const float p = phase * static_cast<float> (tableSize);
            int i = static_cast<int> (p);
            const float f = p - static_cast<float> (i);
            i &= tableSize - 1;
            return t[i] + (t[i + 1] - t[i]) * f;
        }

    private:
        explicit WaveBank (float sr)
        {
            constexpr int order = 12;
            static_assert ((1 << order) == tableSize, "Tabellengröße");
            juce::dsp::FFT fft (order);
            std::vector<float> buf (static_cast<size_t> (tableSize * 2));
            float scale[NumShapes] = { 1.f, 1.f };

            for (int shape = 0; shape < NumShapes; ++shape)
                for (int level = 0; level < levels; ++level)
                {
                    // höchste Grundfrequenz dieser Tabelle
                    const float fTop = 16.f * std::exp2 (static_cast<float> (level + 1) * 0.5f);
                    const int maxH = std::clamp (static_cast<int> (0.45f * sr / fTop), 1, tableSize / 2 - 1);
                    std::fill (buf.begin(), buf.end(), 0.f);
                    for (int h = 1; h <= maxH; ++h)
                    {
                        float amp = 0.f;
                        if (shape == Saw) amp = 1.f / static_cast<float> (h);
                        else if ((h & 1) == 1) amp = 1.f / static_cast<float> (h);
                        // sin(h x) -> imaginärer Anteil
                        buf[static_cast<size_t> (2 * h + 1)] = -amp;
                    }
                    fft.performRealOnlyInverseTransform (buf.data());
                    auto& t = data[static_cast<size_t> (shape)][static_cast<size_t> (level)];
                    for (int i = 0; i < tableSize; ++i) t[static_cast<size_t> (i)] = buf[static_cast<size_t> (i)];
                    t[tableSize] = t[0];
                    if (level == 0)
                    {
                        float pk = 1.0e-9f;
                        for (float v : t) pk = std::max (pk, std::abs (v));
                        scale[shape] = 1.f / pk;           // eine Skalierung für alle Stufen: gleiche Lautheit über die Oktaven
                    }
                    for (auto& v : t) v *= scale[shape];
                }
        }

        std::array<std::array<std::array<float, tableSize + 1>, levels>, NumShapes> data {};
    };
}
