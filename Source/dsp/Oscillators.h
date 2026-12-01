#pragma once

#include <array>
#include <cmath>
#include "DspUtil.h"

// Sinus aus einer selbst berechneten Tabelle (4096 Punkte, linear interpoliert: Fehler < -100 dB).
// Viel schneller als std::sin - wichtig für FM mit 16 Stimmen x 6 Operatoren.
namespace ayx::dsp
{
    // floor ohne Bibliotheksaufruf (std::floor ist ohne SSE4.1 eine Funktion - hier zählt jede Probe)
    inline float fastFloor (float x) noexcept
    {
        const float t = static_cast<float> (static_cast<int> (x));
        return t > x ? t - 1.f : t;
    }

    struct SineTable
    {
        static constexpr int size = 4096;

        static const SineTable& get()
        {
            static const SineTable t;
            return t;
        }

        // Phase in Schwingungen (beliebig groß/negativ)
        inline float operator() (float phase) const noexcept
        {
            const float p = (phase - fastFloor (phase)) * static_cast<float> (size);
            int i = static_cast<int> (p);
            const float f = p - static_cast<float> (i);
            i &= size - 1;                  // Rundung kann genau 1.0 ergeben (Index = size): sicher umklappen
            const float a = data[static_cast<size_t> (i)];
            return a + (data[static_cast<size_t> (i + 1)] - a) * f;
        }

    private:
        SineTable()
        {
            for (int i = 0; i <= size; ++i)
                data[static_cast<size_t> (i)] = static_cast<float> (std::sin (2.0 * 3.14159265358979323846 * static_cast<double> (i) / static_cast<double> (size)));
        }
        std::array<float, size + 1> data {};
    };

    inline float wrap01 (float p) noexcept { return p - fastFloor (p); }

    // Notennummer (auch gebrochen) -> Hz, A4 = 69 = 440 Hz
    inline float noteToHz (float note) noexcept { return 440.f * std::exp2 ((note - 69.f) / 12.f); }
}
