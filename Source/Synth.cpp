#include "Synth.h"

#include <algorithm>
#include <cmath>

namespace ayx
{
    using namespace params;

    namespace
    {
        constexpr float stealFadeSeconds = 0.004f;
        constexpr float busGain = 0.62f;

        float velGain (float vel, float sens) noexcept { return (1.f - sens) + sens * std::pow (vel, 1.4f); }
        float velBright (float vel, float sens) noexcept { return sens * (vel - 0.65f) * 0.6f; }
    }

    //==============================================================================
    void Voice::Layer::setCutoff (float hz, float sampleRate) noexcept
    {
        const float g = std::tan (dsp::pi * std::clamp (hz, 16.f, 0.45f * sampleRate) / sampleRate);
        a1 = 1.f / (1.f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    void Voice::prepare (float sampleRate, std::uint32_t seed)
    {
        sr = sampleRate;
        for (auto& lay : layers)
        {
            for (size_t i = 0; i < lay.engines.size(); ++i)
            {
                if (lay.engines[i] == nullptr) lay.engines[i] = makeEngine (static_cast<EngineType> (i));
                lay.engines[i]->prepare (sr);
            }
            lay.eng = lay.engines[0].get();
            lay.amp.prepare (sr);
            lay.filt.prepare (sr);
        }
        rng = dsp::Rng (seed * 13u + 7u);
        tolPitch = 0.012f * rng.bi();         // +/- 1.2 Cent (nur mit DRIFT PITCH, siehe render)
        tolCut   = 0.05f * rng.bi();          // +/- 0.05 Oktaven
        tolEnv   = 1.f + 0.04f * rng.bi();    // +/- 4 % Hüllkurvenzeiten
        driftPitch.rng = dsp::Rng (seed * 3u + 1u);
        driftPan.rng   = dsp::Rng (seed * 7u + 5u);
        driftCut.rng   = dsp::Rng (seed * 11u + 9u);
        for (auto* d : { &driftPitch, &driftPan, &driftCut }) { d->from = d->rng.bi(); d->to = d->rng.bi(); d->phase = d->rng.uni(); }
        reset();
    }

    void Voice::reset()
    {
        for (auto& lay : layers)
        {
            for (auto& e : lay.engines) if (e != nullptr) e->reset();
            lay.amp.reset(); lay.filt.reset();
            lay.active = false;
            lay.ic1L = lay.ic2L = lay.ic1R = lay.ic2R = 0.f;
            lay.hc1L = lay.hc2L = lay.hc1R = lay.hc2R = 0.f;
            lay.clickEnv = lay.cLo = lay.cHi = 0.f;
        }
        active = false; held = false; sustained = false;
        fadeLeft = 0; fadeTotal = 0; pendingNote = -1;
        glideTotal = glidePos = 0;
    }

    bool Voice::isReleasing() const noexcept
    {
        if (! active) return false;
        for (const auto& lay : layers) if (lay.active && ! lay.amp.releasing()) return false;
        return true;
    }

    float Voice::getLevel() const noexcept
    {
        float m = 0.f;
        for (const auto& lay : layers) if (lay.active) m = std::max (m, lay.amp.value());
        return m;
    }

    void Voice::begin (int n, float velocity, const VoiceContext& c, bool legato)
    {
        note = n;
        vel = std::clamp (velocity, 0.f, 1.f);
        if (! legato) { humanCents = c.humanize * 12.f * rng.bi(); noteCut = c.humanize * 0.3f * rng.bi(); }

        bool any = false;
        for (size_t L = 0; L < 2; ++L)
        {
            auto& lay = layers[L];
            const auto& lc = c.layer[L];
            if (! lc.on)
            {
                if (! legato || ! lay.active) lay.active = false;
                else lay.amp.noteOff();
                any = any || lay.active;
                continue;
            }
            const bool layerLegato = legato && lay.active && lay.type == lc.engine;
            if (! layerLegato)
            {
                lay.amp.reset(); lay.filt.reset();
                lay.ic1L = lay.ic2L = lay.ic1R = lay.ic2R = 0.f;
                lay.hc1L = lay.hc2L = lay.hc1R = lay.hc2R = 0.f;
                lay.first = true;
                lay.penv = 1.f;
                lay.clickEnv = lc.click > 0.0005f ? 1.f : 0.f;
                lay.cLo = lay.cHi = 0.f;
            }
            lay.type = lc.engine;
            lay.eng = lay.engines[static_cast<size_t> (lay.type)].get();
            EngineParams ep = lc.ep;
            ep.velBright = velBright (vel, c.velSens);
            lay.eng->start (dsp::noteToHz (pitch + c.bendSemis + c.tuneSemis + lc.layerSemis + lc.pitchEnv * lay.penv), vel, ep, layerLegato);
            lay.amp.set (lc.att * tolEnv, lc.dec * tolEnv, lc.sus, lc.rel * tolEnv);
            lay.filt.set (lc.fatt * tolEnv, lc.fdec * tolEnv, lc.fsus, lc.frel * tolEnv);
            lay.amp.noteOn();
            lay.filt.noteOn();
            lay.active = true;
            any = true;
        }
        active = any;
        held = true;
        sustained = false;
    }

    void Voice::start (int n, float velocity, const VoiceContext& c, bool glideFromCurrent)
    {
        if (glideFromCurrent && c.glideSeconds > 0.0005f && active)
        {
            glideFrom = pitch; glideTarget = static_cast<float> (n);
            glideTotal = std::max (1, static_cast<int> (c.glideSeconds * sr)); glidePos = 0;
        }
        else
        {
            pitch = glideFrom = glideTarget = static_cast<float> (n);
            glideTotal = glidePos = 0;
        }
        fadeLeft = 0; fadeTotal = 0; pendingNote = -1;
        if (! (glideFromCurrent && active)) vibFade = 0.f;
        for (auto& lay : layers) lay.active = false;
        begin (n, velocity, c, false);
    }

    void Voice::retrigger (int n, float velocity, const VoiceContext& c)
    {
        vibFade = 0.f;
        glideTo (n, c);
        begin (n, velocity, c, true);
    }

    void Voice::glideTo (int n, const VoiceContext& c)
    {
        note = n;
        if (c.glideSeconds > 0.0005f)
        {
            glideFrom = pitch; glideTarget = static_cast<float> (n);
            glideTotal = std::max (1, static_cast<int> (c.glideSeconds * sr)); glidePos = 0;
        }
        else
        {
            pitch = glideFrom = glideTarget = static_cast<float> (n);
            glideTotal = glidePos = 0;
        }
    }

    void Voice::release()
    {
        if (! active) return;
        held = false;
        sustained = false;
        if (fadeLeft > 0 && pendingNote >= 0) return;      // Ton startet gleich und wird dann sofort losgelassen (held = false)
        for (auto& lay : layers)
            if (lay.active)
            {
                lay.amp.noteOff();
                lay.filt.noteOff();
                lay.eng->release();
            }
    }

    void Voice::steal (int n, float velocity)
    {
        pendingNote = n;
        pendingVel = velocity;
        held = true; sustained = false;
        if (! active) { fadeTotal = fadeLeft = 1; active = true; for (auto& lay : layers) { lay.active = false; lay.amp.reset(); } return; }
        if (fadeLeft <= 0) fadeTotal = fadeLeft = std::max (1, static_cast<int> (stealFadeSeconds * sr));
    }

    void Voice::kill()
    {
        if (! active) return;
        pendingNote = -1;
        held = false; sustained = false;
        if (fadeLeft <= 0) fadeTotal = fadeLeft = std::max (1, static_cast<int> (stealFadeSeconds * sr));
    }

    void Voice::render (float* outL, float* outR, int n, const VoiceContext& c) noexcept
    {
        if (! active) return;

        // Ausblenden fertig: neuer Ton (gestohlen) oder Stimme frei
        if (fadeLeft <= 0 && fadeTotal > 0 && pendingNote >= 0)
        {
            const bool wasHeld = held, wasSus = sustained;
            const int pn = pendingNote;
            pendingNote = -1; fadeTotal = 0;
            active = false;
            start (pn, pendingVel, c, false);
            held = wasHeld; sustained = wasSus;
            if (! held && ! sustained) release();
            if (! active) return;
        }

        // Tonhöhe (gemeinsam für beide Layer)
        if (glidePos < glideTotal)
        {
            glidePos = std::min (glideTotal, glidePos + n);
            pitch = glideFrom + (glideTarget - glideFrom) * (static_cast<float> (glidePos) / static_cast<float> (glideTotal));
        }
        const float dInc = c.driftRate * static_cast<float> (n) / sr;
        const float dp = c.driftPitch * 0.01f * driftPitch.next (dInc);
        vibFade = std::min (1.f, vibFade + static_cast<float> (n) / (std::max (0.01f, c.vibDelay) * sr));
        const float semis = pitch + c.bendSemis + c.tuneSemis + dp + humanCents * 0.01f + tolPitch * std::min (1.f, c.driftPitch * 0.34f) + c.vibSemis * vibFade * vibFade;
        const float cutDrift = c.driftCutoff * 1.5f * driftCut.next (dInc * 0.8f);
        const float panDrift = c.driftPan * driftPan.next (dInc * 0.6f);
        const float vb = velBright (vel, c.velSens), vg = velGain (vel, c.velSens);

        // gemeinsamer Ausblend-Verlauf (Stehlen / Abschalten)
        std::array<float, 64> fade {};
        const bool fading = fadeLeft > 0;
        if (fading)
            for (int i = 0; i < n; ++i)
                fade[static_cast<size_t> (i)] = static_cast<float> (std::max (0, fadeLeft - i)) / static_cast<float> (fadeTotal);

        bool any = false;
        for (size_t L = 0; L < 2; ++L)
        {
            auto& lay = layers[L];
            if (! lay.active) continue;
            const auto& lc = c.layer[L];

            EngineParams ep = lc.ep;
            ep.velBright = vb;
            lay.eng->render (tmpL.data(), tmpR.data(), n, dsp::noteToHz (semis + lc.layerSemis + lc.pitchEnv * lay.penv), ep);
            if (lay.penv > 0.f)
            {
                lay.penv *= std::exp (-3.f * static_cast<float> (n) / (std::max (lc.pitchTime, 0.001f) * sr));
                if (lay.penv < 1.0e-4f) lay.penv = 0.f;
            }

            lay.amp.set (lc.att * tolEnv, lc.dec * tolEnv, lc.sus, lc.rel * tolEnv);
            lay.filt.set (lc.fatt * tolEnv, lc.fdec * tolEnv, lc.fsus, lc.frel * tolEnv);

            const float keyOct = lc.keytrack * (pitch + lc.layerSemis - 60.f) / 12.f;
            const float baseOct = keyOct + vb * 2.5f + cutDrift + c.lfoCutOct + tolCut + noteCut;

            // LOW CUT: Koeffizienten nur bei Änderung neu
            const bool hpOn = lc.lowcut > 20.5f;
            if (hpOn && std::abs (lc.lowcut - lay.hFc) > 0.01f)
            {
                lay.hFc = lc.lowcut;
                const float g = std::tan (dsp::pi * std::clamp (lc.lowcut, 16.f, 0.45f * sr) / sr);
                lay.h1 = 1.f / (1.f + g * (g + 1.41421356f));
                lay.h2 = g * lay.h1;
                lay.h3 = g * lay.h2;
            }
            // CLICK: Rauschband ca. 1.5-7 kHz, Abklingzeit ca. 3 ms, lauter bei hartem Anschlag
            const bool clickOn = lay.clickEnv > 1.0e-4f;
            const float clickAmp = lc.click * (0.25f + 0.75f * vel) * 3.6f;
            const float clickDec = std::exp (-1.f / (0.004f * sr));
            const float cLoK = 1.f - std::exp (-2.f * dsp::pi * 7000.f / sr);
            const float cHiK = 1.f - std::exp (-2.f * dsp::pi * 1500.f / sr);
            lay.k = 1.f / (0.6f + std::pow (std::clamp (lc.reso, 0.f, 1.f), 1.5f) * 9.f);
            const float p = std::clamp (lc.pan + panDrift, -1.f, 1.f);
            const float tgtL = std::min (1.f, 1.f - p), tgtR = std::min (1.f, 1.f + p);
            if (lay.first) { lay.gainL = tgtL; lay.gainR = tgtR; lay.first = false; }
            const float stepL = (tgtL - lay.gainL) / static_cast<float> (n), stepR = (tgtR - lay.gainR) / static_cast<float> (n);
            const float gain = lc.levelGain * vg;
            const float fenvOct = lc.fenvAmt * 6.f;

            for (int i = 0; i < n; ++i)
            {
                const auto si = static_cast<size_t> (i);
                const float fe = lay.filt.next();
                if ((i & 15) == 0) lay.setCutoff (lc.cutoff * std::exp2 (baseOct + fenvOct * fe), sr);
                float a = lay.amp.next() * gain;
                if (fading) a *= fade[si];
                float ck = 0.f;
                if (clickOn)
                {
                    const float wn = rng.bi();
                    lay.cLo += (wn - lay.cLo) * cLoK;
                    lay.cHi += (lay.cLo - lay.cHi) * cHiK;
                    ck = (lay.cLo - lay.cHi) * lay.clickEnv * clickAmp * gain * (fading ? fade[si] : 1.f);
                    lay.clickEnv *= clickDec;
                }
                {
                    const float v3 = tmpL[si] - lay.ic2L;
                    const float v1 = lay.a1 * lay.ic1L + lay.a2 * v3;
                    const float v2 = lay.ic2L + lay.a2 * lay.ic1L + lay.a3 * v3;
                    lay.ic1L = 2.f * v1 - lay.ic1L; lay.ic2L = 2.f * v2 - lay.ic2L;
                    float y = v2;
                    if (hpOn)
                    {
                        const float h3v = y - lay.hc2L;
                        const float h1v = lay.h1 * lay.hc1L + lay.h2 * h3v;
                        const float h2v = lay.hc2L + lay.h2 * lay.hc1L + lay.h3 * h3v;
                        lay.hc1L = 2.f * h1v - lay.hc1L; lay.hc2L = 2.f * h2v - lay.hc2L;
                        y = y - 1.41421356f * h1v - h2v;
                    }
                    lay.gainL += stepL;
                    outL[i] += (y * a + ck) * lay.gainL;
                }
                {
                    const float v3 = tmpR[si] - lay.ic2R;
                    const float v1 = lay.a1 * lay.ic1R + lay.a2 * v3;
                    const float v2 = lay.ic2R + lay.a2 * lay.ic1R + lay.a3 * v3;
                    lay.ic1R = 2.f * v1 - lay.ic1R; lay.ic2R = 2.f * v2 - lay.ic2R;
                    float y = v2;
                    if (hpOn)
                    {
                        const float h3v = y - lay.hc2R;
                        const float h1v = lay.h1 * lay.hc1R + lay.h2 * h3v;
                        const float h2v = lay.hc2R + lay.h2 * lay.hc1R + lay.h3 * h3v;
                        lay.hc1R = 2.f * h1v - lay.hc1R; lay.hc2R = 2.f * h2v - lay.hc2R;
                        y = y - 1.41421356f * h1v - h2v;
                    }
                    lay.gainR += stepR;
                    outR[i] += (y * a + ck) * lay.gainR;
                }
            }
            lay.gainL = tgtL; lay.gainR = tgtR;
            if (lay.clickEnv <= 1.0e-4f) lay.clickEnv = 0.f;

            if (! fading && pendingNote < 0 && (lay.amp.idle() || lay.eng->silent()))
            {
                lay.active = false;      // verklungen: Layer schläft
                lay.amp.reset();
            }
            any = any || lay.active;
        }
        if (fading) fadeLeft = std::max (0, fadeLeft - n);

        if (fadeTotal > 0 && fadeLeft <= 0 && pendingNote < 0)
        {
            active = false; fadeTotal = 0;          // fertig ausgeblendet (kill)
            for (auto& lay : layers) { lay.active = false; lay.amp.reset(); }
            return;
        }
        if (! any && pendingNote < 0 && ! fading)
        {
            active = false;
            held = sustained = false;
        }
    }

    //==============================================================================
    Synth::Synth()
    {
        for (const auto& d : defs())
        {
            const auto i = static_cast<size_t> (d.index);
            ranges[i] = rangeOf (d);
            continuous[i] = isContinuous (d);
            normCur[i] = normTgt[i] = ranges[i].convertTo0to1 (d.def);
            real[i] = d.def;
        }
    }

    void Synth::prepare (double sampleRate, int)
    {
        sr = static_cast<float> (sampleRate);
        for (size_t i = 0; i < voices.size(); ++i) voices[i].prepare (sr, 0x9e37u + static_cast<std::uint32_t> (i) * 7919u);
        tape.prepare (sr, chunk);
        wobble.prepare (sr);
        chorus.prepare (sr);
        delay.prepare (sr);
        reverb.prepare (sr, 200.f, 270.f, 0xa11c3u);
        {
            // zwei SVF-Hochpässe (Q 0.54 und 1.31 = Butterworth 4. Ordnung) bei 140 Hz
            const float g = std::tan (dsp::pi * 140.f / sr);
            monoK1 = 1.f / 0.5412f; monoK2 = 1.f / 1.3066f;
            monoG1 = 1.f / (1.f + g * (g + monoK1)); monoG2 = g * monoG1; monoG3 = g * monoG2;
            monoH1 = 1.f / (1.f + g * (g + monoK2)); monoH2 = g * monoH1; monoH3 = g * monoH2;
        }
        shimmer.prepare (sr);
        reverser.prepare (sr);
        atmos.prepare (sr);
        warp.prepare (sr);
        limiter.prepare (sr);
        for (auto& h : revHp) { h = {}; h.r = std::exp (-dsp::twoPi * 140.f / sr); }
        ctx.sr = sr;
        needSnap = true;
        reset();
    }

    void Synth::reset()
    {
        for (auto& v : voices) v.reset();
        tape.reset(); wobble.reset(); chorus.reset(); delay.reset(); reverb.reset(); shimmer.reset(); reverser.reset(); atmos.reset(); warp.reset();
        ms1a = ms2a = ms1b = ms2b = 0.f;
        limiter.reset();
        shL.fill (0.f); shR.fill (0.f);
        stackSize = 0;
        sustainPedal = false;
        bendTarget = bendNow = 0.f;
        needSnap = true;
        fxAsleep = false; quietRun = 0;
        fadeGain = fadeTarget = 1.f;
        peakL = peakR = 0.f;
        voicesPlaying = 0;
    }

    void Synth::fadeIn (bool killVoices) noexcept
    {
        if (killVoices)
        {
            for (auto& v : voices) v.reset();
            stackSize = 0;
            tape.reset(); wobble.reset(); chorus.reset(); delay.reset(); reverb.reset(); shimmer.reset(); reverser.reset(); warp.reset();
            shL.fill (0.f); shR.fill (0.f);
            for (auto& h : revHp) { h.xl = h.yl = h.xr = h.yr = 0.f; }
        }
        needSnap = true;
        fadeTarget = 1.f;
    }

    int Synth::activeVoices() const noexcept
    {
        int a = 0;
        for (const auto& v : voices) if (v.isActive()) ++a;
        return a;
    }

    void Synth::updateParams (int n, bool snap) noexcept
    {
        const float coef = snap ? 1.f : 1.f - std::exp (-static_cast<float> (n) / (0.025f * sr));
        for (size_t i = 0; i < normCur.size(); ++i)
        {
            if (continuous[i])
            {
                const float c = normCur[i] + coef * (normTgt[i] - normCur[i]);
                if (snap || std::abs (c - normCur[i]) > 1.0e-7f)
                {
                    normCur[i] = snap ? normTgt[i] : c;
                    real[i] = ranges[i].convertFrom0to1 (normCur[i]);
                }
            }
            else if (snap || std::abs (normCur[i] - normTgt[i]) > 1.0e-9f)
            {
                normCur[i] = normTgt[i];
                real[i] = ranges[i].snapToLegalValue (ranges[i].convertFrom0to1 (normCur[i]));
            }
        }
        bendNow += (bendTarget - bendNow) * (snap ? 1.f : 1.f - std::exp (-static_cast<float> (n) / (0.004f * sr)));
    }

    void Synth::buildContext() noexcept
    {
        auto v = [this] (int p) { return real[static_cast<size_t> (p)]; };

        for (int L = 0; L < 2; ++L)
        {
            auto& lc = ctx.layer[static_cast<size_t> (L)];
            auto q = [&v, L] (int aParam) { return v (lp (L, aParam)); };
            lc.on = q (AOn) > 0.5f;
            lc.engine = static_cast<EngineType> (std::clamp (juce::roundToInt (q (AEngine)), 0, static_cast<int> (EngineType::NumTypes) - 1));
            lc.ep.bellBright  = q (ABellBright) * 0.01f;
            lc.ep.bellDecay   = q (ABellDecay);
            lc.ep.bellInharm  = q (ABellInharm) * 0.01f;
            lc.ep.pluckDamp   = q (APluckDamp) * 0.01f;
            lc.ep.pluckPick   = q (APluckPick) * 0.01f;
            lc.ep.pluckDecay  = q (APluckDecay);
            lc.ep.padMorph    = q (APadMorph) * 0.01f;
            lc.ep.padUnison   = q (APadUnison) * 0.01f;
            lc.ep.airVowel    = q (AAirVowel) * 0.01f;
            lc.ep.airBreath   = q (AAirBreath) * 0.01f;
            lc.ep.airVibrato  = q (AAirVibrato) * 0.01f;
            lc.ep.keysTone    = q (AKeysTone) * 0.01f;
            lc.ep.keysDecay   = q (AKeysDecay);
            lc.ep.keysWarm    = q (AKeysWarm) * 0.01f;
            lc.ep.voxVowel    = q (AVoxVowel) * 0.01f;
            lc.ep.voxFormant  = q (AVoxFormant) * 0.01f;
            lc.ep.voxMove     = q (AVoxMove) * 0.01f;
            lc.ep.grainDensity = q (AGrainDensity) * 0.01f;
            lc.ep.grainSize    = q (AGrainSize) * 0.01f;
            lc.ep.grainSpread  = q (AGrainSpread) * 0.01f;
            lc.ep.tineTone     = q (ATineTone) * 0.01f;
            lc.ep.tineBark     = q (ATineBark) * 0.01f;
            lc.ep.tineDecay    = q (ATineDecay);
            lc.ep.bodyKind     = juce::roundToInt (q (ABodyKind));
            lc.ep.bodyTone     = q (ABodyTone) * 0.01f;
            lc.ep.bodyLife     = q (ABodyLife) * 0.01f;
            lc.pitchEnv  = q (APitchEnv);
            lc.pitchTime = q (APitchTime) * 0.001f;
            lc.layerSemis = q (AOctave) * 12.f + q (ADetune) * 0.01f;
            // BLEND: links nur A, Mitte beide voll, rechts nur B (weich, gleiche Lautheit in der Mitte)
            const float bl = v (Blend) * 0.01f;
            const float side = L == 0 ? std::clamp (2.f - 2.f * bl, 0.f, 1.f) : std::clamp (2.f * bl, 0.f, 1.f);
            lc.levelGain  = dsp::dbToGain (q (ALevel)) * std::sin (side * dsp::pi * 0.5f);
            lc.pan        = q (APan) * 0.01f;
            lc.cutoff     = q (ACutoff);
            lc.reso       = q (AReso) * 0.01f;
            lc.fenvAmt    = q (AFenvAmt) * 0.01f;
            lc.keytrack   = q (AKeytrack) * 0.01f;
            lc.att = q (AAttack) * 0.001f;  lc.dec = q (ADecay) * 0.001f;  lc.sus = q (ASustain) * 0.01f;  lc.rel = q (ARelease) * 0.001f;
            lc.fatt = q (AFAttack) * 0.001f; lc.fdec = q (AFDecay) * 0.001f; lc.fsus = q (AFSustain) * 0.01f; lc.frel = q (AFRelease) * 0.001f;
            lc.lowcut = q (ALowCut);
            lc.click  = q (AClick) * 0.01f;
        }
        ctx.tuneSemis  = v (Tune) * 0.01f;
        // VIBRATO: gemeinsame Sinus-Phase, setzt pro Ton verzögert ein
        ctx.vibSemis = v (VibDepth) * 0.01f * std::sin (2.f * dsp::pi * vibPhase);
        ctx.bendSemis  = bendNow * v (BendRange);
        ctx.velSens    = v (VelSens) * 0.01f;
        ctx.driftRate   = v (DriftRate);
        ctx.driftPitch  = v (DriftPitch);
        ctx.driftCutoff = v (DriftCutoff) * 0.01f;
        ctx.driftPan    = v (DriftPan) * 0.01f;
        ctx.glideSeconds = v (Glide) * 0.001f;
        ctx.humanize    = v (Humanize) * 0.01f;

        const bool mono = v (PolyMode) > 0.5f;
        if (mono != monoMode)
        {
            monoMode = mono;
            allNotesOff (false);
        }
    }

    void Synth::advanceLfos (int n) noexcept
    {
        auto v = [this] (int p) { return real[static_cast<size_t> (p)]; };
        vibPhase += v (VibRate) * static_cast<float> (n) / sr;      // VIBRATO-Phase
        vibPhase -= std::floor (vibPhase);
        const double bpm = std::clamp (hostInfo.bpm, 20.0, 400.0);
        const double ppqNow = hostInfo.ppq + static_cast<double> (blockPos) / static_cast<double> (sr) * bpm / 60.0;

        auto step = [&] (dsp::Lfo& lfo, int shapeP, int rateP, int syncP, int divP)
        {
            lfo.shape = juce::roundToInt (v (shapeP));
            if (v (syncP) > 0.5f)
            {
                const double cyclesPerBeat = 1.0 / static_cast<double> (divBeats (juce::roundToInt (v (divP))));
                if (hostInfo.playing && hostInfo.hasPpq) lfo.setPhase (static_cast<float> (std::fmod (ppqNow * cyclesPerBeat, 1.0)));
                else lfo.advance (static_cast<float> (static_cast<double> (n) / static_cast<double> (sr) * bpm / 60.0 * cyclesPerBeat));
            }
            else lfo.advance (v (rateP) * static_cast<float> (n) / sr);
        };
        step (lfo1, L1Shape, L1Rate, L1Sync, L1Div);
        step (lfo2, L2Shape, L2Rate, L2Sync, L2Div);

        ctx.lfoCutOct = lfo1.value() * v (L1Depth) * 0.03f;                       // bis +/- 3 Oktaven
        const float d2 = v (L2Depth) * 0.01f;
        lfo2I.set (1.f - d2 * (0.5f - 0.5f * lfo2.value()), n);
    }

    Voice* Synth::findFreeVoice() noexcept
    {
        for (auto& v : voices) if (! v.isActive()) return &v;
        return nullptr;
    }

    Voice* Synth::findVictim() noexcept
    {
        // 1. die leiseste Stimme, die schon ausklingt (Taste los, kein Pedal)
        Voice* best = nullptr;
        for (auto& v : voices)
            if (v.isReleasing() && ! v.isFading() && (best == nullptr || v.getLevel() < best->getLevel())) best = &v;
        if (best != nullptr) return best;
        // 2. die älteste, die nur noch vom Pedal gehalten wird
        for (auto& v : voices)
            if (v.sustained && ! v.held && ! v.isFading() && (best == nullptr || v.age < best->age)) best = &v;
        if (best != nullptr) return best;
        // 3. die älteste überhaupt
        for (auto& v : voices)
            if (! v.isFading() && (best == nullptr || v.age < best->age)) best = &v;
        if (best != nullptr) return best;
        for (auto& v : voices)
            if (best == nullptr || v.age < best->age) best = &v;
        return best;
    }

    void Synth::noteOn (int note, float velocity) noexcept
    {
        velocity = std::max (0.01f, velocity);
        ++ageCounter;

        if (monoMode)
        {
            // Notenstapel: zuletzt gedrückte Taste gewinnt
            for (int i = 0; i < stackSize; ++i)
                if (stack[static_cast<size_t> (i)] == note) { for (int j = i; j < stackSize - 1; ++j) stack[static_cast<size_t> (j)] = stack[static_cast<size_t> (j + 1)]; --stackSize; break; }
            const bool otherHeld = stackSize > 0;
            if (stackSize < static_cast<int> (stack.size())) stack[static_cast<size_t> (stackSize++)] = note;

            for (size_t i = 1; i < voices.size(); ++i) if (voices[i].isActive()) voices[i].kill();
            auto& v = voices[0];
            v.age = ageCounter;
            const bool legato = real[static_cast<size_t> (Legato)] > 0.5f && otherHeld;

            if (v.isActive() && ! v.isFading())
            {
                if (legato) { v.glideTo (note, ctx); v.held = true; v.sustained = false; }
                else v.retrigger (note, velocity, ctx);
            }
            else if (v.isActive()) v.steal (note, velocity);
            else v.start (note, velocity, ctx, true);
            return;
        }

        // Poly: dieselbe Taste noch am Klingen -> diese Stimme neu anschlagen (kurz ausblenden, kein Stapeln)
        for (auto& v : voices)
            if (v.isActive() && v.logicalNote() == note)
            {
                v.steal (note, velocity);
                v.age = ageCounter;
                return;
            }

        if (auto* v = findFreeVoice())
        {
            v->start (note, velocity, ctx, false);
            v->age = ageCounter;
            return;
        }
        if (auto* v = findVictim())
        {
            v->steal (note, velocity);
            v->age = ageCounter;
        }
    }

    void Synth::noteOff (int note) noexcept
    {
        if (monoMode)
        {
            for (int i = 0; i < stackSize; ++i)
                if (stack[static_cast<size_t> (i)] == note) { for (int j = i; j < stackSize - 1; ++j) stack[static_cast<size_t> (j)] = stack[static_cast<size_t> (j + 1)]; --stackSize; break; }

            auto& v = voices[0];
            if (! v.isActive() || v.logicalNote() != note) return;
            if (stackSize > 0)
            {
                v.glideTo (stack[static_cast<size_t> (stackSize - 1)], ctx);      // zurück zur noch gehaltenen Taste
                return;
            }
            if (sustainPedal) { v.held = false; v.sustained = true; }
            else v.release();
            return;
        }

        for (auto& v : voices)
        {
            if (! v.isActive() || v.logicalNote() != note || ! v.held) continue;
            if (sustainPedal) { v.held = false; v.sustained = true; }
            else v.release();
        }
    }

    void Synth::setSustain (bool down) noexcept
    {
        sustainPedal = down;
        if (down) return;
        for (auto& v : voices)
            if (v.isActive() && v.sustained && ! v.held) v.release();
    }

    void Synth::allNotesOff (bool hard) noexcept
    {
        stackSize = 0;
        for (auto& v : voices)
        {
            if (hard) v.kill();
            else v.release();
        }
    }

    void Synth::handle (const juce::MidiMessage& m) noexcept
    {
        if (m.isNoteOn()) noteOn (m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff()) noteOff (m.getNoteNumber());
        else if (m.isPitchWheel()) bendTarget = std::clamp (static_cast<float> (m.getPitchWheelValue() - 8192) / 8192.f, -1.f, 1.f);
        else if (m.isSustainPedalOn()) setSustain (true);
        else if (m.isSustainPedalOff()) setSustain (false);
        else if (m.isAllSoundOff()) allNotesOff (true);
        else if (m.isAllNotesOff()) { sustainPedal = false; allNotesOff (false); }
        else if (m.isResetAllControllers()) { bendTarget = 0.f; setSustain (false); }
    }

    //==============================================================================
    void Synth::process (float* outL, float* outR, int numSamples, const juce::MidiBuffer& midi, const float* normTargets, const HostInfo& host) noexcept
    {
        hostInfo = host;
        for (size_t i = 0; i < normTgt.size(); ++i) normTgt[i] = std::clamp (normTargets[i], 0.f, 1.f);
        if (needSnap)
        {
            updateParams (0, true);
            buildContext();
            const auto& rp = real;
            tapeOnI.reset (rp[TapeOn]); revOnI.reset (rp[RevOn]); outI.reset (dsp::dbToGain (rp[Out])); widthI.reset (rp[Width] * 0.01f);
            shimI.reset (rp[ShimMix] * 0.01f); rvsI.reset (rp[RvsMix] * 0.01f); lfo2I.reset (1.f);
            needSnap = false;
        }

        auto it = midi.cbegin();
        const auto end = midi.cend();
        int pos = 0;
        while (pos < numSamples)
        {
            while (it != end && (*it).samplePosition <= pos) { handle ((*it).getMessage()); ++it; }
            const int next = it != end ? std::min (numSamples, std::max (pos + 1, (*it).samplePosition)) : numSamples;
            const int n = std::min (chunk, next - pos);
            blockPos = pos;
            updateParams (n, false);
            buildContext();
            advanceLfos (n);
            renderChunk (outL + pos, outR + pos, n);
            pos += n;
        }
        for (; it != end; ++it) handle ((*it).getMessage());     // Ereignisse hinter dem Blockende (unsaubere Hosts)

        float pl = 0.f, pr = 0.f;
        for (int i = 0; i < numSamples; ++i) { pl = std::max (pl, std::abs (outL[i])); pr = std::max (pr, std::abs (outR[i])); }
        peakL = std::max (pl, peakL.load (std::memory_order_relaxed));
        peakR = std::max (pr, peakR.load (std::memory_order_relaxed));
        voicesPlaying = activeVoices();
    }

    void Synth::renderChunk (float* l, float* r, int n) noexcept
    {
        std::fill (busL.begin(), busL.begin() + n, 0.f);
        std::fill (busR.begin(), busR.begin() + n, 0.f);
        bool anyVoice = false, anyHeld = false;
        for (auto& vo : voices)
        {
            vo.render (busL.data(), busR.data(), n, ctx);
            anyVoice = anyVoice || vo.isActive();
            anyHeld = anyHeld || (vo.isActive() && (vo.held || vo.sustained));
        }
        // Pegel + LFO 2 (Lautstärke) auf die Stimmen, vor den Effekten (Hall bleibt weich)
        for (int i = 0; i < n; ++i)
        {
            const float g = busGain * lfo2I.next();
            busL[static_cast<size_t> (i)] *= g; busR[static_cast<size_t> (i)] *= g;
        }

        auto v = [this] (int p) { return real[static_cast<size_t> (p)]; };

        // ATMOS: Geräusch-Ebene unter dem Klang (vor den Effekten, damit sie im selben Raum liegt)
        // (läuft, solange Tasten gehalten werden, und klingt danach mit dem Instrument aus)
        atmos.process (busL.data(), busR.data(), n, juce::roundToInt (v (AtmosType)), v (AtmosLevel) * 0.01f, anyHeld);

        // Schlafen: keine Stimme und der Ausgang ist seit 0.5 s still -> Effekte nicht rechnen
        if (fxAsleep && ! anyVoice && ! atmos.audible())
        {
            std::fill (l, l + n, 0.f);
            std::fill (r, r + n, 0.f);
            return;
        }
        if (fxAsleep)
        {
            fxAsleep = false;
            tape.reset(); wobble.reset(); chorus.reset(); delay.reset(); reverb.reset(); shimmer.reset(); reverser.reset(); warp.reset(); limiter.reset();
            shL.fill (0.f); shR.fill (0.f);
        }

        // Tape (GRIT)
        tapeOnI.set (v (TapeOn), n);
        const bool tapeNeeded = v (TapeOn) > 0.5f || tapeOnI.moving() || tapeOnI.cur > 0.f;
        if (tapeNeeded)
        {
            dsp::TapeStage::Params tp;
            tp.drive = v (TapeDrive) * 0.01f;
            tp.crush = v (TapeCrush) * 0.01f;
            tp.hiss  = v (TapeNoise) * 0.01f;
            tp.tone  = v (TapeTone) * 0.01f;
            tape.setParams (tp, n);
            std::copy (busL.begin(), busL.begin() + n, dryL.begin());
            std::copy (busR.begin(), busR.begin() + n, dryR.begin());
            tape.process (busL.data(), busR.data(), n);
            for (int i = 0; i < n; ++i)
            {
                const float g = tapeOnI.next();
                const auto s = static_cast<size_t> (i);
                busL[s] = dryL[s] + (busL[s] - dryL[s]) * g;
                busR[s] = dryR[s] + (busR[s] - dryR[s]) * g;
            }
        }
        if (! tapeNeeded && ! tapeIdle) tape.reset();
        tapeIdle = ! tapeNeeded;

        // VHS-Wobble (läuft immer mit 4 ms Grundverzögerung; aus = Tiefe 0, gleitend)
        wobble.process (busL.data(), busR.data(), n, v (WobOn) > 0.5f ? v (WobDepth) * 0.01f : 0.f, v (WobRate) * 0.01f);

        // Chorus
        chorus.process (busL.data(), busR.data(), n, v (ChoOn) > 0.5f ? v (ChoMix) * 0.01f : 0.f, v (ChoRate), v (ChoDepth) * 0.01f);

        // WARP (ein Effekt nach Wahl)
        {
            const int wt = juce::roundToInt (v (WarpType));
            const double bpm = std::clamp (hostInfo.bpm, 20.0, 400.0);
            const double beats = static_cast<double> (divBeats (juce::roundToInt (v (WarpDiv))));
            const bool sync = v (WarpSync) > 0.5f;
            const float rate = sync ? static_cast<float> (bpm / 60.0 / beats) : v (WarpRate);
            const float slice = static_cast<float> (beats * 60.0 / bpm * static_cast<double> (sr));
            float phase = -1.f;
            if (sync && hostInfo.playing && hostInfo.hasPpq)
            {
                const double ppqNow = hostInfo.ppq + static_cast<double> (blockPos) / static_cast<double> (sr) * bpm / 60.0;
                phase = static_cast<float> (std::fmod (ppqNow / beats, 1.0));
            }
            warp.process (busL.data(), busR.data(), n, wt, v (WarpAmount) * 0.01f, rate, v (WarpMix) * 0.01f, slice, phase);
        }

        // Ping-Pong-Delay (Echos laufen in den Hall)
        {
            const float mix = v (DlyOn) > 0.5f ? v (DlyMix) * 0.01f : 0.f;
            const bool needed = mix > 0.0005f;
            if (needed)
            {
                if (dlyIdle) delay.reset();
                const double bpm = std::clamp (hostInfo.bpm, 20.0, 400.0);
                const float t = v (DlySync) > 0.5f ? static_cast<float> (static_cast<double> (divBeats (juce::roundToInt (v (DlyDiv)))) * 60.0 / bpm) : v (DlyTime) * 0.001f;
                delay.process (busL.data(), busR.data(), n, mix * 0.9f, t, v (DlyFeedback) * 0.01f, v (DlyTone) * 0.01f);
            }
            dlyIdle = ! needed;
        }

        // Hall (SPACE) mit Shimmer und Reverse
        revOnI.set (v (RevOn), n);
        const bool revNeeded = v (RevOn) > 0.5f || revOnI.moving() || revOnI.cur > 0.f;
        const float mix = v (RevMix) * 0.01f;
        revDryI.set (mix < 0.5f ? 1.f : 1.f - (mix - 0.5f) * 1.2f, n);
        revWetI.set (mix * 1.6f, n);
        shimI.set (v (ShimMix) * 0.01f, n);
        rvsI.set (v (RvsMix) * 0.01f, n);
        if (revNeeded)
        {
            dsp::Reverb::Params rp;
            const float size = v (RevSize) * 0.01f;
            rp.size = size;
            rp.decay = v (RevDecay);
            rp.dampHz = v (RevDamp);
            rp.predelayMs = v (RevPredelay);
            rp.diffusion = 0.78f;
            rp.early = 0.35f;
            rp.late = 1.f;
            rp.width = 1.f;
            rp.modDepth = 0.35f;
            rp.erSpread = 0.3f + 0.7f * size;
            if (std::abs (rp.size - revPrm.size) > 1.0e-5f || std::abs (rp.decay - revPrm.decay) > 1.0e-5f || std::abs (rp.dampHz - revPrm.dampHz) > 0.01f
                || std::abs (rp.predelayMs - revPrm.predelayMs) > 1.0e-4f || std::abs (rp.erSpread - revPrm.erSpread) > 1.0e-5f)
            {
                revPrm = rp;
                reverb.setParams (rp);
            }
            // Hall-Eingang ohne tiefe Bässe (12 dB/Okt. ab ~140 Hz), dazu der Shimmer aus dem letzten Abschnitt (Oktave höher)
            const bool shimOn = shimI.cur > 0.0005f || shimI.moving();
            // Shimmer-Rückkopplung: je länger der Hall, desto mehr Energie kommt pro Umlauf zurück.
            // Die Schleifenverstärkung wird deshalb mit der Nachhallzeit gesenkt (bleibt immer unter 1).
            const float shimLoop = 0.55f * std::sqrt (std::min (1.f, 8.f / std::max (0.3f, rp.decay)));
            for (int i = 0; i < n; ++i)
            {
                const auto si = static_cast<size_t> (i);
                const float sg = shimOn ? shimLoop * shimI.cur : 0.f;
                float xl = busL[si] + shL[si] * sg, xr = busR[si] + shR[si] * sg;      // Shimmer auch durch den Hochpass (keine Bass-Schleife)
                for (auto& h : revHp)
                {
                    const float yl = h.r * (h.yl + xl - h.xl); h.xl = xl; h.yl = yl; xl = yl;
                    const float yr = h.r * (h.yr + xr - h.xr); h.xr = xr; h.yr = yr; xr = yr;
                }
                dryL[si] = xl;
                dryR[si] = xr;
            }
            reverb.process (dryL.data(), dryR.data(), wetL.data(), wetR.data(), n);
            if (shimOn) shimmer.process (wetL.data(), wetR.data(), shL.data(), shR.data(), n);
            else { std::fill (shL.begin(), shL.begin() + n, 0.f); std::fill (shR.begin(), shR.begin() + n, 0.f); }
            const bool rvsOn = rvsI.cur > 0.0005f || rvsI.moving();
            if (rvsOn) reverser.process (wetL.data(), wetR.data(), rvL.data(), rvR.data(), n, v (RvsLen) * 0.001f);

            for (int i = 0; i < n; ++i)
            {
                const auto s = static_cast<size_t> (i);
                const float on = revOnI.next();
                const float dry = 1.f + (revDryI.next() - 1.f) * on;
                const float wet = revWetI.next() * on;
                const float sh = shimI.next(), rv = rvsI.next();
                float wl = wetL[s] + shL[s] * sh * 0.5f, wr = wetR[s] + shR[s] * sh * 0.5f;
                if (rvsOn) { wl = wl * (1.f - 0.6f * rv) + rvL[s] * rv * 1.4f; wr = wr * (1.f - 0.6f * rv) + rvR[s] * rv * 1.4f; }
                busL[s] = busL[s] * dry + wl * wet;
                busR[s] = busR[s] * dry + wr * wet;
            }
        }
        if (! revNeeded && ! revIdle) { reverb.reset(); shimmer.reset(); reverser.reset(); shL.fill (0.f); shR.fill (0.f); for (auto& h : revHp) { h.xl = h.yl = h.xr = h.yr = 0.f; } }
        revIdle = ! revNeeded;

        // Breite, Ausgang, Preset-Überblendung, Begrenzer
        widthI.set (v (Width) * 0.01f, n);
        outI.set (dsp::dbToGain (v (Out)), n);
        const float fadeStep = 1.f / (0.008f * sr);
        // PUMP: Sidechain-Pumpen im Takt (Lautstärke fällt auf jedem Schlag in 4 ms ab und kommt wieder)
        const float pumpAmt = v (PumpAmount) * 0.01f;
        const double pumpBpm = std::clamp (hostInfo.bpm, 20.0, 400.0);
        const double pumpBeats = static_cast<double> (divBeats (juce::roundToInt (v (PumpDiv))));
        const double pumpPeriod = pumpBeats * 60.0 / pumpBpm * static_cast<double> (sr);
        double pumpT = 0.0;
        const bool pumpHost = hostInfo.playing && hostInfo.hasPpq;
        if (pumpHost)
        {
            const double ppqNow = hostInfo.ppq + static_cast<double> (blockPos) / static_cast<double> (sr) * pumpBpm / 60.0;
            const double beats = ppqNow / pumpBeats;
            pumpT = (beats - std::floor (beats)) * pumpPeriod;
        }
        else pumpT = std::fmod (pumpFree, pumpPeriod);
        const double pumpAtt = 0.004 * static_cast<double> (sr), pumpRel = 0.55 * pumpPeriod;
        for (int i = 0; i < n; ++i)
        {
            const auto s = static_cast<size_t> (i);
            float g = outI.next();
            const float w = widthI.next();
            if (pumpAmt > 0.0005f)
            {
                const double t = std::fmod (pumpT + i, pumpPeriod);
                const double env = t < pumpAtt ? t / pumpAtt : std::pow (std::max (0.0, 1.0 - (t - pumpAtt) / pumpRel), 2.0);
                g *= 1.f - pumpAmt * static_cast<float> (env);
            }
            fadeGain = fadeTarget > fadeGain ? std::min (fadeTarget, fadeGain + fadeStep) : std::max (fadeTarget, fadeGain - fadeStep);
            const float mid = 0.5f * (busL[s] + busR[s]);
            float side = 0.5f * (busL[s] - busR[s]) * w;
            {
                float v3 = side - ms2a;
                float v1 = monoG1 * ms1a + monoG2 * v3;
                float v2 = ms2a + monoG2 * ms1a + monoG3 * v3;
                ms1a = 2.f * v1 - ms1a; ms2a = 2.f * v2 - ms2a;
                const float hp1 = side - monoK1 * v1 - v2;
                v3 = hp1 - ms2b;
                v1 = monoH1 * ms1b + monoH2 * v3;
                v2 = ms2b + monoH2 * ms1b + monoH3 * v3;
                ms1b = 2.f * v1 - ms1b; ms2b = 2.f * v2 - ms2b;
                side = hp1 - monoK2 * v1 - v2;
            }
            l[i] = (mid + side) * g * fadeGain;
            r[i] = (mid - side) * g * fadeGain;
        }
        pumpFree = std::fmod (pumpFree + n, std::max (1.0, pumpPeriod));
        limiter.process (l, r, n);

        float pk = 0.f;
        for (int i = 0; i < n; ++i) pk = std::max (pk, std::max (std::abs (l[i]), std::abs (r[i])));
        if (! anyVoice && pk < 1.0e-7f) { quietRun += n; if (quietRun > static_cast<int> (0.5f * sr)) fxAsleep = true; }
        else quietRun = 0;
    }
}
