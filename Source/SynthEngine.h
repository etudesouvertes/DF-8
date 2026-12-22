#pragma once
// DF-8 DSP engine: 8-voice virtual analog, 2x oversampled.
//  - PolyBLEP oscillators (saw / pulse / tri / saw+pulse / sine), sub, noise, hard sync
//  - Zero-delay-feedback Moog-style ladder (24/12 dB) with tanh input stage
//  - Oberheim SEM-style TPT state-variable filter, LP-notch-HP morph or BP, saturating integrator
//  - 12 dB high-pass (no resonance) before the main filter, fixed cutoff
//  - Prophet-style Poly Mod (filter env + osc B -> freq A / PW A / cutoff, audio rate)
//  - "Vintage": per-voice component tolerance and slow random pitch/cutoff drift
//  - BBD-style chorus (I / II / I+II) or 3-phase string ensemble, drive, reverb (spring / plate / hall, pre-delay, tone, low cut)
//  - Delay: ping-pong / stereo / mono, tempo sync, high / low cut in the feedback, tape wow. Each effect can be switched off
//  - 3-band EQ (low shelf, mid peak, high shelf) and a 4 / 6 / 8-stage stereo phaser with feedback and tempo sync
//  - Drive: soft / tube / fuzz with a tone tilt. Chorus: rate, depth and mix on top of each mode's own settings
//  - Order: drive -> EQ -> phaser -> chorus -> delay -> reverb
//  - p[] is what the host sets; q[] is what the sound uses. Knobs glide to their new value in a few ms (two one-poles),
//    switches fade: on / off in 10 ms (delay and reverb 30 ms), a new type dips to dry, changes, and comes back.
//    Once nothing moves, q[] is exactly p[], so a held setting sounds exactly as before
#include "Params.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace df8
{

class Engine
{
public:
    static constexpr int N = 8;
    float p[pid::NUM] {};  // what the host sets (the sound follows through q[], below)

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        fs = sr * 2.0f;
        // 47-tap Blackman-windowed sinc decimator (2x -> 1x)
        const float fcut = 0.226f;
        float sum = 0.0f;
        for (int i = 0; i < T; ++i)
        {
            const float n = (float) i - (T - 1) * 0.5f;
            const float x = n == 0.0f ? 2.0f * fcut : std::sin (2.0f * pi * fcut * n) / (pi * n);
            const float w = 0.42f - 0.5f * std::cos (2.0f * pi * i / (T - 1)) + 0.08f * std::cos (4.0f * pi * i / (T - 1));
            h[(size_t) i] = x * w;
            sum += h[(size_t) i];
        }
        for (auto& c : h) c /= sum;

        size_t dl = 1;
        while (dl < (size_t) (sr * (kMaxDelay + 0.1f)) + 4) dl <<= 1;
        dL.assign (dl, 0.0f);
        dR.assign (dl, 0.0f);
        dMask = (int) dl - 1;
        dts = 0.35f * sr;
        rv.prepare (sr);
        held.reserve (128);
        reset();
    }

    void reset()
    {
        std::fill (std::begin (bl), std::end (bl), 0.0f);
        std::fill (std::begin (br), std::end (br), 0.0f);
        std::fill (std::begin (cb), std::end (cb), 0.0f);
        std::fill (dL.begin(), dL.end(), 0.0f);
        std::fill (dR.begin(), dR.end(), 0.0f);
        held.clear();
        std::fill (std::begin (susp), std::end (susp), false);
        for (int i = 0; i < N; ++i) initVoice (v[(size_t) i], i);
        dc[0] = dc[1] = dc[2] = dc[3] = 0.0f;
        c1 = c2 = f1 = f2 = h1L = h1R = wph1 = wph2 = 0.0f;
        dOn = true;
        for (auto& b : eq) b.clear();
        eqActive = phOn = false;
        std::fill (std::begin (eqLast), std::end (eqLast), 1.0e9f);  // サンプルレートが変わっても係数を作り直す
        phPh = 0.0f;
        tubeZ[0] = tubeZ[1] = tiltZ[0] = tiltZ[1] = 0.0f;
        rv.clear();
        rvOn = false;
        // nothing glides or fades after a reset: start right at the settings
        std::copy (std::begin (p), std::end (p), std::begin (q));
        std::copy (std::begin (p), std::end (p), std::begin (qs));
        std::fill (std::begin (moving), std::end (moving), false);
        nMoving = 0;
        ks = 1.0f - std::exp (-1.0f / (0.0015f * sr));
        fadeShort = 1.0f / (0.010f * sr);
        fadeLong = 1.0f / (0.030f * sr);
        for (auto* f : { &fdDrv, &fdEq, &fdPha, &fdCho, &fdDly, &fdRev }) f->w = f->target = 0.0f;
        updateFades();
        for (auto* f : { &fdDrv, &fdEq, &fdPha, &fdCho, &fdDly, &fdRev }) f->w = f->target;
        dInG = rvInG = 1.0f;
        rvOn = true;   // the reverb was just cleared: the first block starts it without a fade-in, as before
    }

    void setBend (float b) { bend = b; }
    void setTempo (float bpm) { tempo = bpm > 1.0f ? bpm : 120.0f; }  // ディレイの Sync に使う（DAW か Tempo のつまみ）
    void setModWheel (float m) { mw = m; }

    void setSustain (bool on)
    {
        sus = on;
        if (! on)
            for (int n = 0; n < 128; ++n)
                if (susp[n]) { susp[n] = false; noteOff (n); }
    }

    void panic()
    {
        held.clear();
        std::fill (std::begin (susp), std::end (susp), false);
        for (auto& vo : v)
        {
            vo.on = vo.act = false;
            vo.ae = 0; vo.as = 0;
            vo.s1 = vo.s2 = vo.s3 = vo.s4 = vo.z1 = vo.z2 = vo.h1 = vo.h2 = 0;
        }
    }

    void noteOn (int n, float vel)
    {
        syncDiscrete();
        removeHeld (n);
        held.push_back (n);
        susp[n] = false;
        const int mode = (int) q[pid::vm];
        if (mode == 0)
        {
            Voice* vo = nullptr;
            for (auto& x : v) if (x.act && x.n == n) { vo = &x; break; }
            if (! vo) for (auto& x : v) if (! x.act) { vo = &x; break; }
            if (! vo)
            {
                // steal oldest released voice, else oldest voice
                for (auto& x : v) if (! x.on && (! vo || x.age < vo->age)) vo = &x;
                if (! vo) for (auto& x : v) if (! vo || x.age < vo->age) vo = &x;
            }
            vo->pan = vo->pb * q[pid::spr];
            vo->det = 0.0f;
            trig (*vo, n, vel, true);
        }
        else
        {
            const int cnt = mode == 1 ? N : 1;
            const bool legato = held.size() > 1 && v[0].on;
            for (int j = 0; j < cnt; ++j)
            {
                auto& vo = v[(size_t) j];
                const float sp = cnt > 1 ? ((float) j / (cnt - 1)) * 2.0f - 1.0f : 0.0f;
                vo.det = sp * q[pid::ud] * 0.35f;
                vo.pan = sp * q[pid::spr];
                trig (vo, n, vel, ! legato);
            }
            for (int j = cnt; j < N; ++j)
                if (v[(size_t) j].on) release (v[(size_t) j]);
        }
    }

    void noteOff (int n)
    {
        syncDiscrete();
        if (sus) { susp[n] = true; return; }
        removeHeld (n);
        const int mode = (int) q[pid::vm];
        if (mode == 0)
        {
            for (auto& vo : v) if (vo.on && vo.n == n) release (vo);
            return;
        }
        const int cnt = mode == 1 ? N : 1;
        if (v[0].n != n || ! v[0].on) return;
        if (! held.empty())
        {
            const int m = held.back();
            for (int j = 0; j < cnt; ++j) trig (v[(size_t) j], m, v[(size_t) j].vel, false);
        }
        else
            for (int j = 0; j < cnt; ++j) release (v[(size_t) j]);
    }

    // nothing glides or fades any more: the sound uses exactly what was set (for the tests)
    bool isSettled() const
    {
        if (nMoving > 0) return false;
        for (auto* f : { &fdDrv, &fdEq, &fdPha, &fdCho, &fdDly, &fdRev }) if (f->w != f->target) return false;
        for (int i = 0; i < pid::arpOn; ++i)
            if (i != pid::fxCho && q[i] != p[i]) return false;   // fxCho: also off while the chorus mode is Off
        return true;
    }

    // 0 idle, 1 releasing, 2 held
    int voiceState (int i) const { const auto& x = v[(size_t) i]; return x.act ? (x.on ? 2 : 1) : 0; }

    void render (float* outL, float* outR, int len)
    {
        syncDiscrete();
        for (int s = 0; s < len; ++s)
        {
            if ((tick++ & 7) == 0) control();
            if (nMoving > 0)
            {
                // the gliding values that set filter coefficients update every sample (not only every 8), so they leave no steps
                const bool eqMoves = moving[pid::eqLo] || moving[pid::eqMid] || moving[pid::eqMf] || moving[pid::eqHi];
                const bool toneMoves = moving[pid::drn];
                glide();
                if (eqMoves) updateEq();
                if (toneMoves) updateTilt();
            }
            for (auto* f : { &fdDrv, &fdEq, &fdPha, &fdCho, &fdDly, &fdRev })
                if (f->w != f->target)
                {
                    const float st = f == &fdDly || f == &fdRev ? fadeLong : fadeShort;
                    f->w = f->target > f->w ? std::min (f->target, f->w + st) : std::max (f->target, f->w - st);
                }
            if (dInG < 1.0f) dInG = std::min (1.0f, dInG + fadeLong);
            if (rvInG < 1.0f) rvInG = std::min (1.0f, rvInG + fadeLong);

            for (int o = 0; o < 2; ++o)
            {
                float a = 0.0f, b = 0.0f;
                for (auto& vo : v)
                    if (vo.act) { const float y = voice (vo); a += y * vo.gl; b += y * vo.gr; }
                bl[bp] = bl[bp + T] = a;
                br[bp] = br[bp + T] = b;
                bp = bp + 1 == T ? 0 : bp + 1;
            }
            float L = 0.0f, R = 0.0f;
            for (int j = 0; j < T; ++j) { L += h[(size_t) j] * bl[bp + j]; R += h[(size_t) j] * br[bp + j]; }

            const float gm = (int) q[pid::vm] == 1 ? 0.24f : 0.36f;
            L *= gm; R *= gm;
            float y = L - dc[0] + 0.9975f * dc[1]; dc[0] = L; dc[1] = y; L = y;
            y = R - dc[2] + 0.9975f * dc[3]; dc[2] = R; dc[3] = y; R = y;

            if (q[pid::fxDrv] > 0.5f && q[pid::drv] > 0.001f)
            {
                const float xL = L, xR = R;
                dd = 1.0f + q[pid::drv] * 8.0f;
                dn2 = 1.0f / std::sqrt (dd);
                // Soft (tanh, as before) / Tube (biased, even harmonics, DC removed) / Fuzz (hard, nearly square)
                const int type = (int) q[pid::drt];
                if (type == 0) { L = th (L * dd) * dn2; R = th (R * dd) * dn2; }
                else if (type == 1)
                {
                    constexpr float bias = 0.3f;
                    const float t0 = th (bias);
                    L = (th (L * dd + bias) - t0) * dn2; R = (th (R * dd + bias) - t0) * dn2;
                    tubeZ[0] += (L - tubeZ[0]) * tubeC; L -= tubeZ[0];
                    tubeZ[1] += (R - tubeZ[1]) * tubeC; R -= tubeZ[1];
                }
                else
                {
                    // ×0.72: about as loud as Soft and Tube across the Amount range (within ~2.5 dB)
                    auto fuzz = [this] (float x) { const float v = x * dd * 3.0f; return std::copysign (1.0f - std::exp (-std::abs (v)), v) * dn2 * 0.72f; };
                    L = fuzz (L); R = fuzz (R);
                }
                // Tone: tilt around 800 Hz (0 = untouched). The low-pass always runs, so turning Tone up starts smoothly
                tiltZ[0] += (L - tiltZ[0]) * tiltC;
                tiltZ[1] += (R - tiltZ[1]) * tiltC;
                if (tiltOn)
                {
                    L = tiltZ[0] * tiltLo + (L - tiltZ[0]) * tiltHi;
                    R = tiltZ[1] * tiltLo + (R - tiltZ[1]) * tiltHi;
                }
                if (fdDrv.w < 1.0f) { const float g = shape (fdDrv.w); L = xL + (L - xL) * g; R = xR + (R - xR) * g; }
            }

            // EQ（全部 0 dB なら何もしない）
            if (eqActive)
            {
                const float xL = L, xR = R;
                for (auto& b : eq) { L = b.run (L, 0); R = b.run (R, 1); }
                if (fdEq.w < 1.0f) { const float g = shape (fdEq.w); L = xL + (L - xL) * g; R = xR + (R - xR) * g; }
            }

            // Phaser: first-order all-pass stages swept by an LFO (the right side a quarter turn later), with feedback
            if (q[pid::fxPha] > 0.5f)
            {
                if (! phOn) { std::fill (&phX[0][0], &phX[0][0] + 2 * 8, 0.0f); std::fill (&phY[0][0], &phY[0][0] + 2 * 8, 0.0f); phFb[0] = phFb[1] = 0.0f; phOn = true; }
                const float fb = q[pid::phF], mix = q[pid::phM];
                const float xL = L, xR = R;
                float* io[2] { &L, &R };
                for (int c = 0; c < 2; ++c)
                {
                    const float a = phA[c];
                    float x = *io[c] + th (phFb[c] * fb);
                    for (int k = 0; k < phStages; ++k)
                    {
                        const float ap = a * x + phX[c][k] - a * phY[c][k];
                        phX[c][k] = x; phY[c][k] = ap;
                        x = ap;
                    }
                    phFb[c] = x;
                    *io[c] = *io[c] * (1.0f - mix) + x * mix;
                }
                if (fdPha.w < 1.0f) { const float g = shape (fdPha.w); L = xL + (L - xL) * g; R = xR + (R - xR) * g; }
            }
            else
                phOn = false;

            const int ch = q[pid::fxCho] > 0.5f ? (int) q[pid::cho] : 0;
            const float xL = L, xR = R;
            const float chDry = 2.0f * (1.0f - q[pid::chM]), chWet = 2.0f * q[pid::chM], chDepth = q[pid::chD];  // Mix 0.5 → 1 / 1
            if (ch == 4)
            {
                // string ensemble: three taps, each swept by a slow and a fast LFO, 120 degrees apart
                eph1 += 0.6f * chRate / sr; if (eph1 >= 1.0f) eph1 -= 1.0f;
                eph2 += 5.9f * chRate / sr; if (eph2 >= 1.0f) eph2 -= 1.0f;
                cb[cw] = (L + R) * 0.5f;
                float t[3];
                for (int k = 0; k < 3; ++k)
                {
                    const float ph = (float) k / 3.0f;
                    const float d = 0.0062f + 0.0011f * chDepth * std::sin (2.0f * pi * (eph1 + ph)) + 0.00013f * chDepth * std::sin (2.0f * pi * (eph2 + ph));
                    t[k] = rd (cb, cw, d * sr, 4095);
                }
                cw = (cw + 1) & 4095;
                c1 += (t[0] + 0.5f * t[1] - c1) * 0.5f; c2 += (t[2] + 0.5f * t[1] - c2) * 0.5f;
                L = L * 0.6f * chDry + c1 * 0.55f * chWet; R = R * 0.6f * chDry + c2 * 0.55f * chWet;
            }
            else if (ch > 0)
            {
                static constexpr float rate[4] = { 0.0f, 0.513f, 0.863f, 9.75f };
                static constexpr float dep[4]  = { 0.0f, 0.0019f, 0.0021f, 0.0004f };
                cph += rate[ch] * chRate / sr; if (cph >= 1.0f) cph -= 1.0f;
                const float tri = 1.0f - 4.0f * std::abs (cph - 0.5f);
                cb[cw] = (L + R) * 0.5f;
                const float w1 = rd (cb, cw, (0.0057f + dep[ch] * chDepth * tri) * sr, 4095);
                const float w2 = rd (cb, cw, (0.0057f - dep[ch] * chDepth * tri) * sr, 4095);
                cw = (cw + 1) & 4095;
                c1 += (w1 - c1) * 0.5f; c2 += (w2 - c2) * 0.5f;
                L = (L * chDry + c1 * chWet) * 0.75f; R = (R * chDry + c2 * chWet) * 0.75f;
            }
            else
            {
                // keep the line filled, so the chorus fades in on what is playing now
                cb[cw] = (L + R) * 0.5f;
                cw = (cw + 1) & 4095;
            }
            if (ch > 0 && fdCho.w < 1.0f) { const float g = shape (fdCho.w); L = xL + (L - xL) * g; R = xR + (R - xR) * g; }

            // Delay. Off skips it; turning it back on starts from silence (like the reverb)
            if (q[pid::fxDly] > 0.5f)
            {
                if (! dOn) { std::fill (dL.begin(), dL.end(), 0.0f); std::fill (dR.begin(), dR.end(), 0.0f); f1 = f2 = h1L = h1R = 0.0f; dOn = true; dInG = 0.0f; }
                // starting from silence, the input fades in too (else the first repeat of a held note would start with a step)
                float iL = L, iR = R;
                if (dInG < 1.0f) { const float g = shape (dInG); iL *= g; iR *= g; }
                dts += (delayTarget - dts) * 0.0004f;
                float d = dts;
                if (wowDepth > 0.0f)
                {
                    // tape wow (0.6 Hz) and flutter (5.3 Hz)
                    wph1 += 0.6f / sr; if (wph1 >= 1.0f) wph1 -= 1.0f;
                    wph2 += 5.3f / sr; if (wph2 >= 1.0f) wph2 -= 1.0f;
                    d += wowDepth * (0.0025f * std::sin (2.0f * pi * wph1) + 0.0003f * std::sin (2.0f * pi * wph2)) * sr;
                }
                const float rl = rdLong (dL.data(), dw, d, dMask), rr = rdLong (dR.data(), dw, d, dMask);
                const float fb = q[pid::dfb];
                const int mode = (int) q[pid::dmd];
                float mx = q[pid::dmx];
                if (fdDly.w < 1.0f) mx *= shape (fdDly.w);
                // feedback filters: Hi Cut (one-pole low-pass; the default is the old fixed 0.35 at 48 kHz) and Lo Cut
                auto loCut = [this] (float x, float& z) { if (! dLoCutOn) return x; z += (x - z) * dLoCut; return x - z; };
                if (mode == 0)
                {
                    // ping-pong: the left line takes the input, each side feeds the other
                    f1 += (rr - f1) * dHiCut; f2 += (rl - f2) * dHiCut;
                    dL[(size_t) dw] = th ((iL + iR) * 0.5f + loCut (f1, h1L) * fb);
                    dR[(size_t) dw] = loCut (f2, h1R) * fb;
                    L += rl * mx; R += rr * mx;
                }
                else if (mode == 1)
                {
                    // stereo: each side repeats itself
                    f1 += (rl - f1) * dHiCut; f2 += (rr - f2) * dHiCut;
                    dL[(size_t) dw] = th (iL + loCut (f1, h1L) * fb);
                    dR[(size_t) dw] = th (iR + loCut (f2, h1R) * fb);
                    L += rl * mx; R += rr * mx;
                }
                else
                {
                    // mono: one line, in the middle
                    f1 += (rl - f1) * dHiCut;
                    dL[(size_t) dw] = th ((iL + iR) * 0.5f + loCut (f1, h1L) * fb);
                    L += rl * mx; R += rl * mx;
                }
                dw = (dw + 1) & dMask;
            }
            else
                dOn = false;

            // Mix 0 or Off skips the reverb (and its CPU); turning it back on starts from silence
            if (q[pid::fxRev] > 0.5f && q[pid::rvm] > 0.0005f)
            {
                if (! rvOn) { rv.clear(); rvOn = true; rvInG = 0.0f; }
                float iL = L, iR = R;
                if (rvInG < 1.0f) { const float g = shape (rvInG); iL *= g; iR *= g; }
                float wl, wr;
                rv.process (iL, iR, (int) q[pid::rvt], q[pid::rvd], q[pid::rvp], q[pid::rvn], q[pid::rvl], wl, wr);
                float mx = q[pid::rvm];
                if (fdRev.w < 1.0f) mx *= shape (fdRev.w);
                L += wl * mx; R += wr * mx;
            }
            else
                rvOn = false;

            const float vg = q[pid::vol] * q[pid::vol] * 1.4f;
            outL[s] = th (L * vg);
            outR[s] = th (R * vg);
        }
    }

private:
    static constexpr float pi = 3.14159265358979f;
    static constexpr int T = 47;

    // Reverb, after the delay. Plate / Hall: 8-line feedback delay network with input diffusion and damping.
    // Spring: two loops, each with a chain of stretched all-passes that smear each pass into a chirp.
    struct Reverb
    {
        static constexpr int NL = 8, ND = 4, NS = 12, K = 2;
        float sr = 48000.0f;
        std::vector<float> lines, diff, pre, spr;  // pre: left then right
        int lsz = 0, dsz = 0, psz = 0, ssz = 0, w = 0;
        float lp[NL] {}, sLp[2] {}, sHp[2] {}, sHx[2] {};
        float ax[2][NS][K] {}, ay[2][NS][K] {};
        float mph = 0.0f;
        float gain[NL] {}, sGain[2] {}, lastDecay = -1.0f;
        int lastType = -1;
        float lastTone = 1.0e9f, lastLoCut = -1.0f, cdPlate = 0, cdHall = 0, cdSpring = 0, cLo = 0;
        float loL = 0, loR = 0;

        static int pow2 (float n) { int s = 1; while (s < (int) n + 4) s <<= 1; return s; }

        void prepare (float rate)
        {
            sr = rate;
            lsz = pow2 (sr * 0.105f);  dsz = pow2 (sr * 0.02f);  psz = pow2 (sr * 0.275f);  ssz = pow2 (sr * 0.05f);
            lines.assign ((size_t) (lsz * NL), 0.0f);
            diff.assign ((size_t) (dsz * ND * 2), 0.0f);
            pre.assign ((size_t) (psz * 2), 0.0f);
            lastTone = 1.0e9f;
            lastLoCut = -1.0f;
            spr.assign ((size_t) (ssz * 2), 0.0f);
            clear();
        }

        void clear()
        {
            std::fill (lines.begin(), lines.end(), 0.0f);
            std::fill (diff.begin(), diff.end(), 0.0f);
            std::fill (pre.begin(), pre.end(), 0.0f);
            std::fill (spr.begin(), spr.end(), 0.0f);
            std::fill (std::begin (lp), std::end (lp), 0.0f);
            for (int c = 0; c < 2; ++c) { sLp[c] = sHp[c] = sHx[c] = 0.0f; }
            loL = loR = 0.0f;
            for (auto& a : ax) for (auto& b : a) for (auto& x : b) x = 0.0f;
            for (auto& a : ay) for (auto& b : a) for (auto& x : b) x = 0.0f;
        }

        float at (const std::vector<float>& b, int base, int size, float d) const
        {
            const float pos = (float) w - d;
            const float fl = std::floor (pos);
            const int i = (int) fl;
            const float fr = pos - fl;
            const float a = b[(size_t) (base + (i & (size - 1)))];
            return a + (b[(size_t) (base + ((i + 1) & (size - 1)))] - a) * fr;
        }

        // Schroeder all-pass on diffuser k (of 2 * ND)
        float allpass (int k, float x, float d, float g)
        {
            const float z = at (diff, k * dsz, dsz, d);
            const float u = x + g * z;
            diff[(size_t) (k * dsz + (w & (dsz - 1)))] = u;
            return z - g * u;
        }

        // preDelay: seconds added to the room's own (Hall has 18 ms). tone: -1..1 moves the damping ±2 octaves.
        // loCut: Hz, high-pass on the input (20 = off). At 0 / 0 / 20 this is exactly the reverb from before
        void process (float inL, float inR, int type, float decay, float preDelay, float tone, float loCut, float& outL, float& outR)
        {
            static constexpr float plateMs[NL] { 9.3f, 11.9f, 14.7f, 17.3f, 20.9f, 23.7f, 27.1f, 31.3f };
            static constexpr float hallMs[NL]  { 37.1f, 43.7f, 51.3f, 59.9f, 67.1f, 73.7f, 83.9f, 97.3f };
            static constexpr float diffMs[2][ND] { { 1.7f, 2.9f, 4.3f, 6.1f }, { 6.1f, 8.9f, 12.7f, 17.3f } };
            static constexpr float loopMs[2] { 33.3f, 41.9f };
            constexpr float twoPi = 6.2831853f;
            const float ms = sr * 0.001f;
            if (decay != lastDecay || type != lastType)
            {
                // feedback gain for each line so the tail falls 60 dB in "decay" seconds
                const float* lenMs = type == 2 ? hallMs : plateMs;
                for (int i = 0; i < NL; ++i) gain[i] = std::pow (10.0f, -3.0f * (lenMs[i] * 0.001f) / decay);
                for (int c = 0; c < 2; ++c) sGain[c] = std::pow (10.0f, -3.0f * (loopMs[c] * 0.001f) / (decay * 1.6f));  // the loop filters take the rest
                lastDecay = decay; lastType = type;
            }
            if (tone != lastTone)
            {
                const float k = std::pow (2.0f, 2.0f * tone), top = 0.45f * sr;
                cdPlate = 1.0f - std::exp (-twoPi * std::min (8500.0f * k, top) / sr);
                cdHall = 1.0f - std::exp (-twoPi * std::min (4800.0f * k, top) / sr);
                cdSpring = 1.0f - std::exp (-twoPi * std::min (4200.0f * k, top) / sr);
                lastTone = tone;
            }
            if (loCut != lastLoCut)
            {
                cLo = 1.0f - std::exp (-twoPi * loCut / sr);
                lastLoCut = loCut;
            }
            if (loCut > 20.5f)
            {
                loL += (inL - loL) * cLo; inL -= loL;
                loR += (inR - loR) * cLo; inR -= loR;
            }
            // pre-delay (both sides)
            const float extra = preDelay * sr;
            pre[(size_t) (w & (psz - 1))] = inL;
            pre[(size_t) (psz + (w & (psz - 1)))] = inR;
            auto delayed = [&] (float d, float& l, float& r) { l = at (pre, 0, psz, d); r = at (pre, psz, psz, d); };
            if (extra > 0.5f && type != 2)
                delayed (extra, inL, inR);

            if (type == 0)
            {
                // two springs, left and right
                const float cl = cdSpring, ch = std::exp (-twoPi * 110.0f / sr);
                float o[2];
                for (int c = 0; c < 2; ++c)
                {
                    const float len = loopMs[c] * ms;
                    float y = at (spr, c * ssz, ssz, len);
                    o[c] = y;
                    sLp[c] += (y - sLp[c]) * cl;                    // damping
                    const float hp = ch * (sHp[c] + sLp[c] - sHx[c]); // remove the low end the loop would pile up
                    sHx[c] = sLp[c]; sHp[c] = hp;
                    float x = (c == 0 ? inL : inR) * 0.6f + hp * sGain[c];
                    for (int s = 0; s < NS; ++s)
                    {
                        // y[n] = a x[n] + x[n-K] - a y[n-K]
                        constexpr float a = 0.62f;
                        const float yy = a * x + ax[c][s][K - 1] - a * ay[c][s][K - 1];
                        for (int k = K - 1; k > 0; --k) { ax[c][s][k] = ax[c][s][k - 1]; ay[c][s][k] = ay[c][s][k - 1]; }
                        ax[c][s][0] = x; ay[c][s][0] = yy;
                        x = yy;
                    }
                    spr[(size_t) (c * ssz + (w & (ssz - 1)))] = x;
                }
                outL = o[0] * 0.7f + o[1] * 0.2f;
                outR = o[1] * 0.7f + o[0] * 0.2f;
            }
            else
            {
                const bool hall = type == 2;
                const float* lenMs = hall ? hallMs : plateMs;
                if (hall)
                    delayed (18.0f * ms + extra, inL, inR);
                float x = (inL + inR) * 0.5f;
                for (int k = 0; k < ND; ++k) x = allpass (k, x, diffMs[hall ? 1 : 0][k] * ms, 0.7f);
                const float cd = hall ? cdHall : cdPlate;
                mph += 0.37f / sr; if (mph >= 1.0f) mph -= 1.0f;
                const float mod = std::sin (twoPi * mph) * 0.25f * ms;
                float y[NL], sum = 0.0f;
                for (int i = 0; i < NL; ++i)
                {
                    const float d = lenMs[i] * ms + (i == 0 ? mod : i == 4 ? -mod : 0.0f);
                    lp[i] += (at (lines, i * lsz, lsz, d) - lp[i]) * cd;
                    y[i] = lp[i] * gain[i];
                    sum += y[i];
                }
                const float hh = sum * (2.0f / NL);  // Householder feedback matrix
                float l = 0.0f, r = 0.0f;
                for (int i = 0; i < NL; ++i)
                {
                    lines[(size_t) (i * lsz + (w & (lsz - 1)))] = y[i] - hh + x * 0.5f;
                    (i & 1 ? r : l) += (i & 2 ? -y[i] : y[i]);
                }
                outL = l * 0.32f;
                outR = r * 0.32f;
            }
            ++w;
        }
    };

    struct Voice
    {
        int i = 0, n = 60;
        float sn = 60;
        bool on = false, act = false;
        uint32_t age = 0;
        float vel = 1, p1 = 0, p2 = 0, p3 = 0, ps = 0;
        float ae = 0, fe = 0; int as = 0, fst = 0;
        float s1 = 0, s2 = 0, s3 = 0, s4 = 0, z1 = 0, z2 = 0, h1 = 0, h2 = 0;
        float dn[4] {}, tol[5] {};
        float pb = 0, pan = 0, det = 0;
        float i1 = .001f, i2 = .001f, i3 = .001f, g = .1f, k = 0, R = 1, dg = 1;
        float ca = .01f, cd = .99f, cr = .99f, ca2 = .01f, cd2 = .99f, cr2 = .99f;
        float pw1 = .5f, pw2 = .5f, va = 1, gl = .7f, gr = .7f;
        float lt = 0, trem = 1;  // seconds since the note started (for the LFO delay), tremolo gain
    };

    float sr = 48000.0f, fs = 96000.0f;
    std::array<Voice, N> v;
    std::array<float, T> h {};
    float bl[2 * T] {}, br[2 * T] {};
    int bp = 0;
    float cb[4096] {};
    int cw = 0;
    float cph = 0, c1 = 0, c2 = 0, eph1 = 0, eph2 = 0;
    std::vector<float> dL, dR;
    int dw = 0, dMask = 0;
    float dts = 0, f1 = 0, f2 = 0, h1L = 0, h1R = 0, wph1 = 0, wph2 = 0;
    static constexpr float kMaxDelay = 3.0f;  // 秒（Sync で長い拍を選んだとき）
    float tempo = 120.0f, delayTarget = 0, dHiCut = 0.35f, dLoCut = 0, wowDepth = 0;
    bool dLoCutOn = false, dOn = true;
    Reverb rv;
    bool rvOn = false;
    float dc[4] {};
    float mw = 0, bend = 0;
    bool sus = false;
    std::vector<int> held = std::vector<int> (0);
    bool susp[128] {};
    float lph = 0, lv = 0, sh = 0, lpv = 0, lfv = 0, lpwv = 0, lav = 0;
    uint32_t tick = 0, ageCounter = 0, rng = 0x9E3779B9u;
    float dd = 1, dn2 = 1;
    // drive: Tube's DC removal, Tone's tilt; chorus: rate / depth multipliers and dry / wet (1 / 1 = as before)
    float tubeZ[2] {}, tubeC = 0, tiltZ[2] {}, tiltC = 0, tiltLo = 1, tiltHi = 1;
    bool tiltOn = false;
    float chRate = 1;

    void updateTilt()
    {
        const float tone = q[pid::drn];
        tiltOn = std::abs (tone) > 0.001f;
        tiltC = 1.0f - std::exp (-2.0f * pi * 800.0f / sr);
        tiltHi = std::pow (10.0f, tone * 6.0f / 20.0f);
        tiltLo = 1.0f / tiltHi;
    }

    // What the sound uses (p[] is what was set): see the top of the file
    float q[pid::NUM] {}, qs[pid::NUM] {};
    bool moving[pid::arpOn] {};
    int movingList[pid::arpOn] {}, nMoving = 0;
    float ks = 0.01f, fadeShort = 0.002f, fadeLong = 0.001f;
    struct Fade { float w = 1.0f, target = 1.0f; };
    Fade fdDrv, fdEq, fdPha, fdCho, fdDly, fdRev;
    float dInG = 1.0f, rvInG = 1.0f;  // input fade-in of the delay / reverb when they start from silence

    static float shape (float w) { return w * w * (3.0f - 2.0f * w); }  // S-curve: no corner where a fade starts or ends

    // switches that change the sound at once (in the voices), and the effect switches that fade (updateFades)
    static bool isSwitch (int i)
    {
        using namespace pid;
        switch (i)
        {
            case o1w: case o1o: case o2w: case o2o: case o2s: case sync: case o3w: case o3o: case ft: case fsm:
            case pmF: case pmPW: case pmC: case lw: case lwh: case vm: case dsy: case phS: return true;
            default: return false;
        }
    }
    static bool isFaded (int i)
    {
        using namespace pid;
        switch (i)
        {
            case fxDrv: case drt: case fxEq: case fxPha: case phSt: case fxCho: case cho: case fxDly: case dmd: case fxRev: case rvt: return true;
            default: return false;
        }
    }

    static bool isFrequency (int i)
    {
        using namespace pid;
        return i == fc || i == hpf || i == lr || i == dhc || i == dlc || i == rvl || i == eqMf || i == phR;
    }

    void syncDiscrete()
    {
        for (int i : { pid::o1w, pid::o1o, pid::o2w, pid::o2o, pid::o2s, pid::sync, pid::o3w, pid::o3o, pid::ft, pid::fsm,
                       pid::pmF, pid::pmPW, pid::pmC, pid::lw, pid::lwh, pid::vm, pid::dsy, pid::phS })
            q[i] = p[i];
    }

    // knobs that changed start gliding (checked every 8 samples)
    void findMoving()
    {
        for (int i = 0; i < pid::arpOn; ++i)
            if (! moving[i] && q[i] != p[i] && ! isSwitch (i) && ! isFaded (i))
            {
                moving[i] = true;
                qs[i] = q[i];
                movingList[nMoving++] = i;
            }
    }

    // every sample: two one-poles (1.5 ms each) toward p[], then exactly p[] once close enough (1e-5 of the value,
    // 1e-4 octave for a frequency) or once a step no longer changes anything (float runs out of digits)
    void glide()
    {
        for (int j = 0; j < nMoving; ++j)
        {
            const int i = movingList[j];
            const float t = p[i];
            bool done;
            if (isFrequency (i) && t > 0.0f && q[i] > 0.0f && qs[i] > 0.0f)
            {
                // frequencies glide in octaves, so a long jump does not rush through the low end
                const float lt = std::log2 (t), ls0 = std::log2 (qs[i]), lq0 = std::log2 (q[i]);
                const float ls = ls0 + (lt - ls0) * ks, lq = lq0 + (ls - lq0) * ks;
                qs[i] = std::exp2 (ls); q[i] = std::exp2 (lq);
                done = (std::abs (lt - lq) <= 1.0e-4f && std::abs (lt - ls) <= 1.0e-4f) || (ls == ls0 && lq == lq0);
            }
            else
            {
                const float s0 = qs[i], q0 = q[i];
                qs[i] += (t - qs[i]) * ks;
                q[i] += (qs[i] - q[i]) * ks;
                const float tol = 1.0e-5f * (1.0f + std::abs (t));
                done = (std::abs (t - q[i]) <= tol && std::abs (t - qs[i]) <= tol) || (qs[i] == s0 && q[i] == q0);
            }
            if (done)
            {
                q[i] = qs[i] = t;
                moving[i] = false;
                movingList[j--] = movingList[--nMoving];
            }
        }
    }

    // Effect switches: a stage that is turned off fades out, then stops; one that changes type fades out with the old type,
    // takes the new one, and fades back in. q[] of the stage's own switch says whether it runs (also while it fades out)
    void updateFades()
    {
        auto stage = [this] (Fade& f, int runId, bool want, int cfgId)
        {
            const bool change = cfgId >= 0 && q[cfgId] != p[cfgId] && (cfgId != pid::cho || p[cfgId] > 0.5f);
            if (change && f.w > 0.0f)
                f.target = 0.0f;
            else
            {
                if (change)
                {
                    q[cfgId] = p[cfgId];
                    if (cfgId == pid::dmd) dOn = false;   // the lines were filled the other way: start again from silence
                    if (cfgId == pid::rvt) rvOn = false;
                }
                f.target = want ? 1.0f : 0.0f;
            }
            q[runId] = f.w > 0.0f || f.target > 0.0f ? 1.0f : 0.0f;
        };
        stage (fdDrv, pid::fxDrv, p[pid::fxDrv] > 0.5f, pid::drt);
        stage (fdEq, pid::fxEq, p[pid::fxEq] > 0.5f, -1);
        stage (fdPha, pid::fxPha, p[pid::fxPha] > 0.5f, pid::phSt);
        stage (fdCho, pid::fxCho, p[pid::fxCho] > 0.5f && p[pid::cho] > 0.5f, pid::cho);
        stage (fdDly, pid::fxDly, p[pid::fxDly] > 0.5f, pid::dmd);
        stage (fdRev, pid::fxRev, p[pid::fxRev] > 0.5f, pid::rvt);
    }

    // EQ: three biquads (RBJ), transposed direct form II, left and right
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] {}, z2[2] {};
        float run (float x, int c)
        {
            const float y = b0 * x + z1[c];
            z1[c] = b1 * x - a1 * y + z2[c];
            z2[c] = b2 * x - a2 * y;
            return y;
        }
        void set (double B0, double B1, double B2, double A0, double A1, double A2)
        {
            b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0); a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
        }
        void clear() { z1[0] = z1[1] = z2[0] = z2[1] = 0.0f; }
    };
    Biquad eq[3];
    bool eqActive = false;
    float eqLast[4] { 1.0e9f, 1.0e9f, 1.0e9f, 1.0e9f };

    void updateEq()
    {
        const bool on = q[pid::fxEq] > 0.5f
                        && (std::abs (q[pid::eqLo]) > 0.05f || std::abs (q[pid::eqMid]) > 0.05f || std::abs (q[pid::eqHi]) > 0.05f);
        if (on && ! eqActive)
            for (auto& b : eq) b.clear();
        eqActive = on;
        if (! on || (q[pid::eqLo] == eqLast[0] && q[pid::eqMid] == eqLast[1] && q[pid::eqMf] == eqLast[2] && q[pid::eqHi] == eqLast[3]))
            return;
        eqLast[0] = q[pid::eqLo]; eqLast[1] = q[pid::eqMid]; eqLast[2] = q[pid::eqMf]; eqLast[3] = q[pid::eqHi];
        const double twoPi = 6.283185307179586;
        auto shelf = [&] (Biquad& b, double f, double gainDb, bool high)
        {
            const double A = std::pow (10.0, gainDb / 40.0), w = twoPi * std::min (f, 0.45 * sr) / sr;
            const double cs = std::cos (w), al = std::sin (w) / 2.0 * std::sqrt (2.0), sa = 2.0 * std::sqrt (A) * al;
            if (high)
                b.set (A * ((A + 1) + (A - 1) * cs + sa), -2 * A * ((A - 1) + (A + 1) * cs), A * ((A + 1) + (A - 1) * cs - sa),
                       (A + 1) - (A - 1) * cs + sa, 2 * ((A - 1) - (A + 1) * cs), (A + 1) - (A - 1) * cs - sa);
            else
                b.set (A * ((A + 1) - (A - 1) * cs + sa), 2 * A * ((A - 1) - (A + 1) * cs), A * ((A + 1) - (A - 1) * cs - sa),
                       (A + 1) + (A - 1) * cs + sa, -2 * ((A - 1) + (A + 1) * cs), (A + 1) + (A - 1) * cs - sa);
        };
        shelf (eq[0], 150.0, q[pid::eqLo], false);
        {
            const double A = std::pow (10.0, q[pid::eqMid] / 40.0), w = twoPi * std::min ((double) q[pid::eqMf], 0.45 * sr) / sr;
            const double cs = std::cos (w), al = std::sin (w) / (2.0 * 0.9);
            eq[1].set (1 + al * A, -2 * cs, 1 - al * A, 1 + al / A, -2 * cs, 1 - al / A);
        }
        shelf (eq[2], 6000.0, q[pid::eqHi], true);
    }

    // Phaser
    float phX[2][8] {}, phY[2][8] {}, phFb[2] {}, phA[2] {}, phPh = 0.0f;
    int phStages = 4;
    bool phOn = false;

    void updatePhaser (float dt)
    {
        if (q[pid::fxPha] <= 0.5f)
            return;
        static constexpr float beats[9] { 0, 0.25f, 0.5f, 1, 2, 4, 8, 16, 32 };  // LFO の 1 周（四分音符いくつ分）
        const int sync = std::clamp ((int) q[pid::phS], 0, 8);
        const float rate = sync > 0 ? tempo / (60.0f * beats[sync]) : q[pid::phR];
        phPh += rate * dt;
        if (phPh >= 1.0f) phPh -= std::floor (phPh);
        phStages = 4 + 2 * std::clamp ((int) q[pid::phSt], 0, 2);
        for (int c = 0; c < 2; ++c)
        {
            const float lfo = 0.5f - 0.5f * std::cos (2.0f * pi * (phPh + 0.25f * (float) c));  // 0..1
            const float fc = std::min (200.0f * std::exp2 (6.0f * q[pid::phD] * lfo), 0.4f * sr);
            const float t = std::tan (pi * fc / sr);
            phA[c] = (t - 1.0f) / (t + 1.0f);
        }
    }
    float hg = 0, hk = 1;  // high-pass coefficients (same for every voice)

    float rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) rng * (2.0f / 4294967296.0f) - 1.0f; }
    float rnd01() { return rnd() * 0.5f + 0.5f; }

    static float th (float x) { return x < -3.0f ? -1.0f : x > 3.0f ? 1.0f : x * (27.0f + x * x) / (27.0f + 9.0f * x * x); }

    static float blep (float t, float dt)
    {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }

    static float wave (float ph, float dt, int w, float pw)
    {
        if (w == 0) return 2.0f * ph - 1.0f - blep (ph, dt);
        if (w == 1 || w == 3)
        {
            float y = ph < pw ? 1.0f : -1.0f;
            y += blep (ph, dt);
            float t = ph - pw; if (t < 0.0f) t += 1.0f;
            y -= blep (t, dt);
            if (w == 3) return 0.5f * (y + 2.0f * ph - 1.0f - blep (ph, dt));
            return y;
        }
        if (w == 2) return 4.0f * std::abs (ph - 0.5f) - 1.0f;
        return std::sin (2.0f * pi * ph);
    }

    // Long delay line: the whole samples and the fraction apart, so the fraction stays exact however far the write
    // position has run (pos = w - d in float loses it once w is large)
    static float rdLong (const float* b, int w, float d, int mask)
    {
        const int di = (int) d;
        const float f = d - (float) di;
        const int i = w - di;
        const float a = b[i & mask];
        return a + (b[(i - 1) & mask] - a) * f;
    }

    static float rd (const float* b, int w, float d, int mask)
    {
        const float pos = (float) w - d;
        const float fl = std::floor (pos);
        const int i = (int) fl;
        const float fr = pos - fl;
        const float a = b[i & mask];
        return a + (b[(i + 1) & mask] - a) * fr;
    }

    void initVoice (Voice& x, int i)
    {
        x = Voice();
        x.i = i;
        x.p1 = rnd01(); x.p2 = rnd01(); x.p3 = rnd01();
        for (auto& t : x.tol) t = rnd();
        x.pb = (i % 2 ? 1.0f : -1.0f) * (float) ((i >> 1) + 1) / 4.0f;
        x.pan = x.pb;
    }

    void removeHeld (int n) { held.erase (std::remove (held.begin(), held.end(), n), held.end()); }

    void trig (Voice& x, int n, float vel, bool retrig)
    {
        if (! x.act || q[pid::gl] <= 0.0005f) x.sn = (float) n;
        x.n = n; x.vel = vel; x.age = ++ageCounter; x.on = true;
        if (retrig) { x.as = 1; x.fst = 1; x.lt = 0; }
        x.act = true;
        controlVoice (x);
    }

    static void release (Voice& x) { x.on = false; x.as = 3; x.fst = 3; }

    void control()
    {
        const float dt = 8.0f / sr;
        findMoving();
        updateFades();
        // delay: time (Sync = beats at the tempo) and the feedback filters
        {
            static constexpr float beats[15] { 0, 0.125f, 1.0f / 6.0f, 0.25f, 0.375f, 1.0f / 3.0f, 0.5f, 0.75f,
                                               2.0f / 3.0f, 1.0f, 1.5f, 4.0f / 3.0f, 2.0f, 3.0f, 4.0f };
            const int sync = std::clamp ((int) q[pid::dsy], 0, 14);
            const float seconds = sync > 0 ? beats[sync] * 60.0f / tempo : q[pid::dt];
            delayTarget = std::clamp (seconds, 0.02f, kMaxDelay) * sr;
            // 初期値（3291 Hz）は前の固定の係数 0.35 そのもの（どのサンプルレートでも前と同じ音に）
            dHiCut = std::abs (q[pid::dhc] - 3291.0f) < 0.5f ? 0.35f : 1.0f - std::exp (-2.0f * pi * q[pid::dhc] / sr);
            dLoCutOn = q[pid::dlc] > 20.5f;
            dLoCut = 1.0f - std::exp (-2.0f * pi * q[pid::dlc] / sr);
            wowDepth = q[pid::dwo];
        }
        updateEq();
        updatePhaser (dt);
        {
            tubeC = 1.0f - std::exp (-2.0f * pi * 10.0f / sr);
            updateTilt();
            chRate = std::exp2 (2.0f * q[pid::chR]);   // 0 → exactly 1
        }
        lph += q[pid::lr] * dt;
        bool wrapped = false;
        if (lph >= 1.0f) { lph -= 1.0f; wrapped = true; }
        float l;
        switch ((int) q[pid::lw])
        {
            case 0: l = 1.0f - 4.0f * std::abs (lph - 0.5f); break;
            case 1: l = std::sin (2.0f * pi * lph); break;
            case 2: l = 1.0f - 2.0f * lph; break;
            case 3: l = lph < 0.5f ? 1.0f : -1.0f; break;
            default: if (wrapped) sh = rnd(); l = sh; break;
        }
        lv += (l - lv) * 0.35f;
        const float L = lv * (q[pid::lwh] > 0.5f ? mw : 1.0f);
        lpv = L * q[pid::lp] * q[pid::lp] * 12.0f;
        lfv = L * q[pid::lf] * 4.0f;
        lpwv = L * q[pid::lpw];
        lav = L;
        for (auto& x : v) if (x.act) { x.lt += dt; controlVoice (x); }
        hg = std::tan (pi * std::min (q[pid::hpf], fs * 0.42f) / fs);
        hk = 1.0f / (1.0f + 1.41421356f * hg + hg * hg);
    }

    void controlVoice (Voice& x)
    {
        const float vin = q[pid::vin];
        if (! (std::abs (x.s4) + std::abs (x.z1) + std::abs (x.z2) + std::abs (x.h2) < 1e4f)) x.s1 = x.s2 = x.s3 = x.s4 = x.z1 = x.z2 = x.h1 = x.h2 = 0;
        if (q[pid::gl] > 0.0005f) x.sn += ((float) x.n - x.sn) * (1.0f - std::exp (-8.0f / (q[pid::gl] * sr)));
        else x.sn = (float) x.n;
        for (auto& d : x.dn) d += (rnd() - d) * 0.004f;

        // LFO delay: each voice's modulation fades in over "ldl" seconds from its note-on
        const float fade = q[pid::ldl] > 0.001f ? std::min (1.0f, x.lt / q[pid::ldl]) : 1.0f;
        x.trem = 1.0f - q[pid::la] * fade * (0.5f - 0.5f * lav);

        const float c = vin * 3.5f;
        const float base = x.sn + bend * q[pid::pb] + x.det + lpv * fade;
        const float pe = q[pid::pmF] > 0.5f ? q[pid::pmFe] * x.fe * 24.0f : 0.0f;
        const float n1 = base + (q[pid::o1o] - 2) * 12 + pe + x.dn[0] * c + x.tol[0] * vin * 0.06f;
        const float n2 = base + (q[pid::o2o] - 2) * 12 + q[pid::o2s] + q[pid::o2f] / 100.0f + x.dn[1] * c + x.tol[1] * vin * 0.06f;
        const float n3 = base + (q[pid::o3o] - 2) * 12 + q[pid::o3f] / 100.0f + x.dn[2] * c + x.tol[2] * vin * 0.06f;
        auto inc = [this] (float nn) { return std::min (440.0f * std::exp2 ((nn - 69.0f) / 12.0f) / fs, 0.45f); };
        x.i1 = inc (n1); x.i2 = inc (n2); x.i3 = inc (n3);

        const float vf = 1.0f - q[pid::fvel] + q[pid::fvel] * x.vel;
        const float oc = std::log2 (q[pid::fc]) + q[pid::fenv] * x.fe * 8.0f * vf + q[pid::fkey] * (x.sn - 60.0f) / 12.0f + lfv * fade
                       + (q[pid::pmC] > 0.5f ? q[pid::pmFe] * x.fe * 5.0f : 0.0f) + x.tol[3] * vin * 0.2f + x.dn[3] * vin * 0.4f;
        const float fc = std::max (16.0f, std::min ({ std::exp2 (oc), 22000.0f, fs * 0.42f }));
        x.g = std::tan (pi * fc / fs);
        x.k = q[pid::fr] * 4.4f;
        x.R = std::max (0.012f, 1.0f - q[pid::fr]);
        x.dg = 0.7f + q[pid::fdr] * 4.0f;

        const float tf = 1.0f + x.tol[4] * vin * 0.12f;
        x.ca  = 1.0f - std::exp (-1.466f / (std::max (q[pid::aa] * tf, 5e-4f) * fs));
        x.cd  = std::exp (-4.0f / (q[pid::ad] * tf * fs));
        x.cr  = std::exp (-4.0f / (q[pid::ar] * tf * fs));
        x.ca2 = 1.0f - std::exp (-1.466f / (std::max (q[pid::fa] * tf, 5e-4f) * fs));
        x.cd2 = std::exp (-4.0f / (q[pid::fd] * tf * fs));
        x.cr2 = std::exp (-4.0f / (q[pid::frl] * tf * fs));

        auto cl = [] (float y) { return std::clamp (y, 0.02f, 0.98f); };
        x.pw1 = cl (q[pid::o1pw] + lpwv * fade * 0.45f + (q[pid::pmPW] > 0.5f ? q[pid::pmFe] * x.fe * 0.45f : 0.0f));
        x.pw2 = cl (q[pid::o2pw] + lpwv * fade * 0.45f);
        x.va = 1.0f - q[pid::avel] + q[pid::avel] * x.vel;
        const float a = (std::clamp (x.pan, -1.0f, 1.0f) + 1.0f) * pi * 0.25f;
        x.gl = std::cos (a); x.gr = std::sin (a);
    }

    // Zero-delay-feedback 4-pole ladder, nonlinearity at the feedback summing point
    static float ladder (Voice& x, float in, float g, int tap)
    {
        const float k = x.k, G = g / (1.0f + g), ig = 1.0f - G, G2 = G * G, G3 = G2 * G, G4 = G3 * G;
        const float xi = in * (1.0f + k * 0.3f);
        const float S = ig * (G3 * x.s1 + G2 * x.s2 + G * x.s3 + x.s4);
        const float e = (G4 * xi + S) / (1.0f + k * G4);
        const float u = th (xi - k * e);
        float t = (u - x.s1) * G;  const float y1 = t + x.s1; x.s1 = y1 + t;
        t = (y1 - x.s2) * G;       const float y2 = t + x.s2; x.s2 = y2 + t;
        t = (y2 - x.s3) * G;       const float y3 = t + x.s3; x.s3 = y3 + t;
        t = (y3 - x.s4) * G;       const float y4 = t + x.s4; x.s4 = y4 + t;
        return tap == 1 ? y2 : y4;
    }

    // TPT state-variable filter with soft-saturating band-pass integrator (OTA-like)
    float sem (Voice& x, float in, float g) const
    {
        const float R = x.R, hh = 1.0f / (1.0f + 2.0f * R * g + g * g);
        const float hp = (in - (2.0f * R + g) * x.z1 - x.z2) * hh;
        const float band = g * hp + x.z1;
        x.z1 = th ((g * hp + band) * 0.5f) * 2.0f;
        const float lp = g * band + x.z2;
        x.z2 = g * band + lp;
        if (q[pid::fsm] > 0.5f) return band * (R * 2.0f + 0.15f);
        const float m = q[pid::fmo];
        return m < 0.5f ? lp + hp * (m * 2.0f) : hp + lp * (2.0f - m * 2.0f);
    }

    float voice (Voice& x)
    {
        if (x.as == 1) { x.ae += (1.3f - x.ae) * x.ca; if (x.ae >= 1.0f) { x.ae = 1.0f; x.as = 2; } }
        else if (x.as == 2) x.ae = q[pid::as] + (x.ae - q[pid::as]) * x.cd;
        else if (x.as == 3) { x.ae *= x.cr; if (x.ae < 1e-4f) { x.ae = 0; x.as = 0; x.act = false; return 0.0f; } }
        if (x.fst == 1) { x.fe += (1.3f - x.fe) * x.ca2; if (x.fe >= 1.0f) { x.fe = 1.0f; x.fst = 2; } }
        else if (x.fst == 2) x.fe = q[pid::fs] + (x.fe - q[pid::fs]) * x.cd2;
        else if (x.fst == 3) x.fe *= x.cr2;

        const float i2 = x.i2;
        const float o2 = wave (x.p2, i2, (int) q[pid::o2w], x.pw2);
        x.p2 += i2;
        bool synced = false;
        if (x.p2 >= 1.0f) { x.p2 -= 1.0f; synced = true; }

        float i1 = x.i1;
        const float pmO2 = q[pid::pmO2];
        if (q[pid::pmF] > 0.5f && pmO2 > 0.0f)
            i1 = std::min (std::abs (i1 * (1.0f + pmO2 * o2 * 1.8f)), 0.45f);

        const float o1 = wave (x.p1, i1, (int) q[pid::o1w], x.pw1);
        const float sb = wave (x.ps, i1 * 0.5f, 1, 0.5f);
        x.p1 += i1; x.ps += i1 * 0.5f;
        if (x.p1 >= 1.0f) x.p1 -= 1.0f;
        if (x.ps >= 1.0f) x.ps -= 1.0f;
        if (synced && q[pid::sync] > 0.5f) { x.p1 = (x.p2 / i2) * i1; x.p1 -= std::floor (x.p1); x.ps = x.p1 * 0.5f; }

        const int w3 = (int) q[pid::o3w];
        const float o3 = wave (x.p3, x.i3, w3 == 3 ? 4 : w3, 0.5f);
        x.p3 += x.i3; if (x.p3 >= 1.0f) x.p3 -= 1.0f;

        const float nz = rnd();
        float in = (o1 * q[pid::o1l] + o2 * q[pid::o2l] + o3 * q[pid::o3l] + o1 * o2 * q[pid::ring] + sb * q[pid::sub] + nz * q[pid::noise]) * 0.55f * x.dg + nz * 1e-6f;

        if (q[pid::hpf] > 20.5f)
        {
            // 2-pole TPT state-variable high-pass, Q 0.707
            const float hp = (in - (1.41421356f + hg) * x.h1 - x.h2) * hk;
            const float hb = hg * hp + x.h1;
            x.h1 = hg * hp + hb;
            const float hl = hg * hb + x.h2;
            x.h2 = hg * hb + hl;
            in = hp;
        }

        float g = x.g;
        if (q[pid::pmC] > 0.5f && pmO2 > 0.0f) g *= 1.0f + pmO2 * o2 * 0.85f;

        const int ft = (int) q[pid::ft];
        float y;
        if (ft < 2) y = ladder (x, in, g, ft);
        else if (ft == 2) y = th (sem (x, in, g));
        else y = ladder (x, sem (x, in, g), g, 0);
        return y * x.ae * x.va * x.trem;
    }
};

} // namespace df8
