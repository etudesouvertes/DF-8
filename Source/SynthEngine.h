#pragma once
// DF-8 DSP engine: 8-voice virtual analog, 2x oversampled.
//  - PolyBLEP oscillators (saw / pulse / tri / saw+pulse / sine), sub, noise, hard sync
//  - Osc B can leave the keyboard and run at a fixed frequency (0.5 Hz - 8 kHz), for the ring modulator, Poly Mod and sync
//  - Zero-delay-feedback Moog-style ladder (24/12 dB) with tanh input stage
//  - Oberheim SEM-style TPT state-variable filter, LP-notch-HP morph or BP, saturating integrator
//  - 12 dB high-pass (no resonance) before the main filter, fixed cutoff
//  - Prophet-style Poly Mod (filter env + osc B -> freq A / PW A / cutoff, audio rate). With Sync, the sub follows osc B (the pitch heard)
//  - "Vintage": per-voice component tolerance and slow random pitch/cutoff drift
//  - Poly: the voices take turns, as in a hardware polysynth, so every note has its own place left to right and its own tolerances
//  - BBD-style chorus (I / II / I+II) or 3-phase string ensemble, drive, reverb (spring / plate / hall, pre-delay, tone, low cut)
//  - Delay: ping-pong / stereo / mono, tempo sync, high / low cut in the feedback, tape wow. Each effect can be switched off
//  - 3-band EQ (low shelf, mid peak, high shelf) and a 4 / 6 / 8-stage stereo phaser with feedback and tempo sync
//  - Drive: soft / tube / fuzz with a tone tilt. Chorus: rate, depth and mix on top of each mode's own settings
//  - LFO 1 and LFO 2, each free or in time with the tempo (in step with the song position while the host plays)
//  - Aftertouch, per key or per channel (or the mod wheel): cutoff, vibrato and level
//  - Poly can stack 2, 3 or 4 voices on each note. The tuning of A4 can be set
//  - Order: drive -> EQ -> phaser -> chorus -> delay -> reverb
//  - Sounds the same at every sample rate: constants tuned at 48 kHz are scaled above it, and the reverb runs at 44.1 / 48 kHz
//  - p[] is what the host sets; q[] is what the sound uses. Knobs glide to their new value in a few ms (two one-poles),
//    switches fade: on / off in 10 ms (delay and reverb 30 ms), a new type dips to dry, changes, and comes back.
//    Once nothing moves, q[] is exactly p[], so a held setting sounds exactly as before.
//    A sounding voice that takes a new note glides the same way in velocity and pan (Mono, or when all 8 voices are busy)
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

        // Constants per sample (or per 8 samples), tuned at 48 kHz: exactly these up to 48 kHz, smaller steps above it
        const float r = sr > 48000.0f ? 48000.0f / sr : 1.0f;
        rt = Rates();
        if (r < 1.0f)
        {
            rt.dcR = 1.0f - 0.0025f * r;
            rt.choLp = 1.0f - std::pow (0.5f, r);
            rt.dlyLp = 1.0f - std::pow (0.65f, r);
            rt.dlyTime = 0.0004 * (double) r;
            rt.drift = 0.004f * r;
            rt.driftIn = 1.0f / std::sqrt (r);
            rt.semSat = r;
            rt.noiseHold = std::max (1, (int) std::lround (1.0f / r));
        }

        size_t dl = 1;
        while (dl < (size_t) (sr * (kMaxDelay + 0.1f)) + 4) dl <<= 1;
        dL.assign (dl, 0.0f);
        dR.assign (dl, 0.0f);
        dMask = (int) dl - 1;
        // the reverb runs at 44.1 / 48 kHz: at higher rates at a half, a quarter... of the rate
        rvStages = 0;
        float rvRate = sr;
        while (rvRate >= 80000.0f && rvStages < kMaxRvStages) { rvRate *= 0.5f; ++rvStages; }
        rv.prepare (rvRate);
        held.reserve (128);
        reset();
    }

    void reset()
    {
        rng = kSeed;  // the same tolerances, drift and noise every time: a voice does not change when the host prepares again
        turn = 0;     // and the same voice for the first note
        clearPath();
        std::fill (dL.begin(), dL.end(), 0.0f);
        std::fill (dR.begin(), dR.end(), 0.0f);
        held.clear();
        std::fill (std::begin (susp), std::end (susp), false);
        sus = false;  // the pedal, too: its "up" may never come (the host was stopped)
        for (int i = 0; i < N; ++i) initVoice (v[(size_t) i], i);
        lfo1 = lfo2 = Lfo();
        beatOn = false;
        std::fill (std::begin (poly), std::end (poly), 0.0f);
        chTouch = polyMax = 0.0f;
        cph = eph1 = eph2 = wph1 = wph2 = phPh = 0.0f;
        bp = cw = dw = 0;
        tick = 0;
        noiseCount = 0;
        dOn = true;
        dCount = dMask + 1;  // the lines were just cleared: all of it may be read
        eqActive = false;
        std::fill (std::begin (eqLast), std::end (eqLast), 1.0e9f);  // サンプルレートが変わっても係数を作り直す
        clearReverb();
        rvOn = false;
        // nothing glides or fades after a reset: start right at the settings
        std::copy (std::begin (p), std::end (p), std::begin (q));
        std::copy (std::begin (p), std::end (p), std::begin (qs));
        std::fill (std::begin (moving), std::end (moving), false);
        nMoving = 0;
        ks = 1.0f - std::exp (-1.0f / (0.0015f * sr));
        kw = 1.0f - std::exp (-8.0f / (0.005f * sr));
        kt = 1.0f - std::exp (-8.0f / (0.012f * sr));
        fadeShort = 1.0f / (0.010f * sr);
        fadeLong = 1.0f / (0.030f * sr);
        for (auto* f : fades()) { f->w = f->target = 0.0f; f->flush = false; }
        updateFades();
        for (auto* f : fades()) f->w = f->target;
        dInG = rvInG = 1.0f;
        rvOn = true;   // the reverb was just cleared: the first block starts it without a fade-in, as before
        hpW = shape (fdHpf.w);
        byW = shape (fdByp.w);
        wheel.jump (wheel.t);
        mixG.jump (mixGain());
        updateDelayTime();
        dts = delayTarget;
    }

    void setBend (float b) { bend = b; }
    void setTempo (float bpm) { tempo = bpm > 1.0f ? bpm : 120.0f; }  // ディレイの Sync に使う（DAW か Tempo のつまみ）
    // Hear the sound without the filter (cutoff, resonance and high-pass), to check what the filter does. Not a part of the voice.
    // Drive stays, so the level stays close. The filter keeps running underneath: switching back is smooth
    void setFilterBypass (bool b) { bypassFilter = b; }
    void setModWheel (float m) { wheel.t = m; }

    // Aftertouch (0..1): of the channel, and of one key. The harder of the two counts for each voice.
    // With the arpeggiator on, its notes are not the keys that are pressed: then the hardest key counts for all of them
    void setPressure (float t) { chTouch = t; }
    void setPolyPressure (int n, float t)
    {
        if (n < 0 || n > 127 || poly[n] == t) return;
        poly[n] = t;
        polyMax = *std::max_element (std::begin (poly), std::end (poly));
    }
    void setPolyPressureForAll (bool all) { polyForAll = all; }
    // What the Touch knobs follow now, for the screen
    float touchLevel() const { return touch (std::max (chTouch, polyMax), wheel.t); }

    // A4 in Hz. Osc B at a fixed frequency stays where it is
    void setTuning (float hz) { tuneA = hz; tuneOct = std::log2 (hz / 440.0f); }

    // The song position in beats (quarter notes) at the next sample, while the host plays: synced LFOs keep to it.
    // Call after setTempo
    void setBeat (double b)
    {
        beatOn = true;
        beat = b + (double) ((8 - (tick & 7)) & 7) * beatsPerSample();
    }
    void clearBeat() { beatOn = false; }

    // The first key after none was held: without a song position, synced LFOs start here
    void restartLfos()
    {
        if (beatOn) return;
        if (p[pid::lsy] > 0.5f) { lfo1.ph = 0.0f; lfo1.fresh = true; }
        if (p[pid::l2s] > 0.5f) { lfo2.ph = 0.0f; lfo2.fresh = true; }
    }

    // LFO Sync: the length of one cycle in beats (1 = 1/32 ... 14 = 8/1; 1/1 is one bar of 4/4)
    static float lfoBeats (int sync)
    {
        static constexpr float beats[15] { 0, 0.125f, 1.0f / 6.0f, 0.25f, 1.0f / 3.0f, 0.5f, 0.75f, 2.0f / 3.0f, 1.0f, 1.5f, 2.0f, 4.0f, 8.0f, 16.0f, 32.0f };
        return beats[std::clamp (sync, 0, 14)];
    }

    void setSustain (bool on)
    {
        sus = on;
        if (on) return;
        // every key let go while the pedal was down goes at once: Mono and Unison must not step back through them
        held.erase (std::remove_if (held.begin(), held.end(), [this] (int n) { return susp[n]; }), held.end());
        for (int n = 0; n < 128; ++n)
            if (susp[n]) { susp[n] = false; noteOff (n); }
    }

    // Stops everything at once, without a click: the voices fade out in 10 ms, the delay and the reverb in 30 ms
    // (then they start again from silence). Also lets go of the pedal
    void panic()
    {
        held.clear();
        std::fill (std::begin (susp), std::end (susp), false);
        sus = false;
        for (auto& x : v)
            if (x.act) { x.on = false; x.dying = x.gliding = true; }
        fdDly.flush = fdRev.flush = true;
    }

    // Empties the voices and the effects at once, for when the output is muted already (bypass). Keys pressed from now on
    // are remembered and start to sound with the next render; the pedal and the wheels stay where they are
    void silence()
    {
        held.clear();
        std::fill (std::begin (susp), std::end (susp), false);
        for (auto& x : v) stop (x);
        clearPath();
        dOn = rvOn = false;
    }

    // MIDI "all notes off": every note goes, also those the pedal holds. The pedal itself stays where it is
    void allNotesOff()
    {
        syncDiscrete();
        held.clear();
        std::fill (std::begin (susp), std::end (susp), false);
        for (auto& x : v)
            if (x.on) release (x);
    }

    void noteOn (int n, float vel)
    {
        syncDiscrete();
        if (! polyForAll) setPolyPressure (n, 0.0f);  // a new touch: what was left of the last one does not count
        removeHeld (n);
        held.push_back (n);
        susp[n] = false;
        const int mode = (int) q[pid::vm];
        if (mode == 0)
        {
            // Stack: the voices work in groups of 1 to 4, one group for each note
            const int size = std::clamp ((int) q[pid::stk], 0, 3) + 1, groups = N / size;
            auto any = [&] (int g, auto test)
            {
                for (int j = 0; j < size; ++j) if (test (v[(size_t) (g * size + j)])) return true;
                return false;
            };
            auto isOn = [] (const Voice& x) { return x.on; };
            auto age = [&] (int g) { return v[(size_t) (g * size)].age; };
            // a key played again while it still sounds: the same voices
            int g = -1;
            for (int j = 0; j < groups && g < 0; ++j)
                if (any (j, [n] (const Voice& x) { return x.act && x.n == n; })) g = j;
            if (g < 0)
            {
                // else the groups take turns: the next silent one after the last that was given a key
                for (int j = 0; j < groups && g < 0; ++j)
                    if (const int k = (turn + j) % groups; ! any (k, [] (const Voice& x) { return x.act; })) g = k;
                if (g < 0)
                {
                    // steal the oldest released one, else the oldest
                    for (int j = 0; j < groups; ++j) if (! any (j, isOn) && (g < 0 || age (j) < age (g))) g = j;
                    if (g < 0) for (int j = 0; j < groups; ++j) if (g < 0 || age (j) < age (g)) g = j;
                }
                turn = (g + 1) % groups;
            }
            for (int j = 0; j < size; ++j)
            {
                auto& x = v[(size_t) (g * size + j)];
                place (x, size > 1 ? j : -1, size);
                if (size > 1)
                {
                    if (g & 1) x.panPos = -x.panPos;  // the sharp side changes from note to note
                    x.lev = 1.0f / std::sqrt ((float) size);
                }
                trig (x, n, vel, true);
            }
        }
        else
        {
            const int cnt = mode == 1 ? N : 1;
            const bool legato = held.size() > 1 && v[0].on;
            for (int j = 0; j < cnt; ++j)
            {
                auto& vo = v[(size_t) j];
                place (vo, j, cnt);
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
        if (nMoving > 0 || mixG.v != mixG.t) return false;
        for (auto* f : { &fdDrv, &fdEq, &fdPha, &fdCho, &fdDly, &fdRev, &fdHpf, &fdByp }) if (f->w != f->target || f->flush) return false;
        for (int i = 0; i < pid::arpOn; ++i)
            if (i != pid::fxCho && q[i] != p[i]) return false;   // fxCho: also off while the chorus mode is Off
        return true;
    }

    // The delay's time in seconds: the knob, or beats at a tempo (sync: 1 = 1/32 ... 14 = 1/1)
    static float delaySeconds (int sync, float seconds, float bpm)
    {
        static constexpr float beats[15] { 0, 0.125f, 1.0f / 6.0f, 0.25f, 0.375f, 1.0f / 3.0f, 0.5f, 0.75f,
                                           2.0f / 3.0f, 1.0f, 1.5f, 4.0f / 3.0f, 2.0f, 3.0f, 4.0f };
        if (sync > 0) seconds = beats[std::min (sync, 14)] * 60.0f / (bpm > 1.0f ? bpm : 120.0f);  // a tempo a host cannot mean: as in setTempo
        while (seconds > kMaxDelay) seconds *= 0.5f;  // a long note at a slow tempo: half of it, so the repeats stay on the beat
        return std::max (seconds, 0.02f);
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
            for (auto* f : fades())
                if (f->w != f->target)
                {
                    const float st = f == &fdDly || f == &fdRev ? fadeLong : fadeShort;
                    f->w = f->target > f->w ? std::min (f->target, f->w + st) : std::max (f->target, f->w - st);
                    if (f == &fdHpf) hpW = shape (f->w);
                    if (f == &fdByp) byW = shape (f->w);
                }
            if (dInG < 1.0f) dInG = std::min (1.0f, dInG + fadeLong);
            if (rvInG < 1.0f) rvInG = std::min (1.0f, rvInG + fadeLong);
            mixG.step (ks);
            for (auto& vo : v)
                if (vo.act && vo.gliding) glideVoice (vo);

            for (int o = 0; o < 2; ++o)
            {
                newNoise = ++noiseCount >= rt.noiseHold;
                if (newNoise) noiseCount = 0;
                float a = 0.0f, b = 0.0f;
                for (auto& vo : v)
                    if (vo.act) { const float y = voice (vo); a += y * vo.gl.v; b += y * vo.gr.v; }
                bl[bp] = bl[bp + T] = a;
                br[bp] = br[bp + T] = b;
                bp = bp + 1 == T ? 0 : bp + 1;
            }
            float L = 0.0f, R = 0.0f;
            for (int j = 0; j < T; ++j) { L += h[(size_t) j] * bl[bp + j]; R += h[(size_t) j] * br[bp + j]; }

            L *= mixG.v; R *= mixG.v;
            float y = L - dc[0] + rt.dcR * dc[1]; dc[0] = L; dc[1] = y; L = y;
            y = R - dc[2] + rt.dcR * dc[3]; dc[2] = R; dc[3] = y; R = y;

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
                c1 += (t[0] + 0.5f * t[1] - c1) * rt.choLp; c2 += (t[2] + 0.5f * t[1] - c2) * rt.choLp;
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
                c1 += (w1 - c1) * rt.choLp; c2 += (w2 - c2) * rt.choLp;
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
                // (what is still in the lines is not read: dCount counts the samples written since)
                if (! dOn) { dCount = 0; dts = delayTarget; f1 = f2 = h1L = h1R = 0.0f; dOn = true; dInG = 0.0f; }
                // starting from silence, the input fades in too (else the first repeat of a held note would start with a step)
                float iL = L, iR = R;
                if (dInG < 1.0f) { const float g = shape (dInG); iL *= g; iR *= g; }
                dts += (delayTarget - dts) * rt.dlyTime;
                double d = dts;
                if (wowDepth > 0.0f)
                {
                    // tape wow (0.6 Hz) and flutter (5.3 Hz)
                    wph1 += 0.6f / sr; if (wph1 >= 1.0f) wph1 -= 1.0f;
                    wph2 += 5.3f / sr; if (wph2 >= 1.0f) wph2 -= 1.0f;
                    d += wowDepth * (0.0025f * std::sin (2.0f * pi * wph1) + 0.0003f * std::sin (2.0f * pi * wph2)) * sr;
                }
                float rl = 0.0f, rr = 0.0f;
                if ((int) d < dCount) { rl = rdLong (dL.data(), dw, d, dMask); rr = rdLong (dR.data(), dw, d, dMask); }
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
                if (dCount <= dMask) ++dCount;
            }
            else
                dOn = false;

            // Mix 0 or Off skips the reverb (and its CPU); turning it back on starts from silence
            if (q[pid::fxRev] > 0.5f && q[pid::rvm] > 0.0005f)
            {
                if (! rvOn) { clearReverb(); rvOn = true; rvInG = 0.0f; }
                float iL = L, iR = R;
                if (rvInG < 1.0f) { const float g = shape (rvInG); iL *= g; iR *= g; }
                float wl, wr;
                runReverb (rvStages, iL, iR, wl, wr);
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
    friend struct EngineTestAccess;  // tests/EngineTest.cpp looks inside

    static constexpr float pi = 3.14159265358979f;
    static constexpr int T = 47;
    static constexpr uint32_t kSeed = 0x9E3779B9u;

    struct Rates
    {
        float dcR = 0.9975f;       // DC blocker
        float choLp = 0.5f;        // the chorus's low-pass
        float dlyLp = 0.35f;       // the delay's Hi Cut at its default
        double dlyTime = 0.0004;   // how fast the delay time follows
        float drift = 0.004f, driftIn = 1.0f;  // Vintage drift (every 8 samples)
        float semSat = 1.0f;       // how much of the SEM's saturation one sample takes
        int noiseHold = 1;         // 2x samples per noise value, so noise is as loud in the audible range
    } rt;

    // A value that glides like the knobs (two one-poles) and ends exactly on its target
    struct Smooth
    {
        float v = 1.0f, s = 1.0f, t = 1.0f;
        void jump (float x) { v = s = t = x; }
        bool moving() const { return v != t || s != t; }
        void step (float k)
        {
            if (! moving()) return;
            const float s0 = s, v0 = v;
            s += (t - s) * k;
            v += (s - v) * k;
            if ((std::abs (t - v) <= 1.0e-5f && std::abs (t - s) <= 1.0e-5f) || (s == s0 && v == v0)) v = s = t;
        }
    };

    // Reverb, after the delay. Plate / Hall: 8-line feedback delay network with input diffusion and damping.
    // Spring: two loops, each with a chain of stretched all-passes that smear each pass into a chirp.
    // Made for 44.1 / 48 kHz; at higher rates it runs at a half, a quarter... (runReverb), so it sounds the same
    struct Reverb
    {
        static constexpr int NL = 8, ND = 4, NS = 12, K = 2;
        float sr = 48000.0f;
        std::vector<float> lines, diff, pre, spr;  // pre: left then right
        int lsz = 0, dsz = 0, psz = 0, ssz = 0, wMask = 0, w = 0;  // sizes are powers of two; w wraps at the largest
        float lp[NL] {}, sLp[2] {}, sHp[2] {}, sHx[2] {};
        float ax[2][NS][K] {}, ay[2][NS][K] {};
        float mph = 0.0f;
        float gain[NL] {}, sGain[2] {}, lastDecay = -1.0f;
        int lastType = -1;
        float lastTone = 1.0e9f, lastLoCut = -1.0f, cdPlate = 0, cdHall = 0, cdSpring = 0, cLo = 0, cHp = 0;
        float loL = 0, loR = 0;
        double extra = 0;    // pre-delay in samples, as it is now: moves slowly to a new time (no clicks)
        bool fresh = true;   // just cleared: start right at the set pre-delay

        static int pow2 (float n) { int s = 1; while (s < (int) n + 4) s <<= 1; return s; }

        void prepare (float rate)
        {
            sr = rate;
            lsz = pow2 (sr * 0.105f);  dsz = pow2 (sr * 0.02f);  psz = pow2 (sr * 0.275f);  ssz = pow2 (sr * 0.05f);
            wMask = std::max ({ lsz, dsz, psz, ssz }) - 1;
            w = 0;
            mph = 0.0f;
            lastDecay = -1.0f;
            cHp = std::exp (-6.2831853f * 110.0f / sr);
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
            fresh = true;
            for (auto& a : ax) for (auto& b : a) for (auto& x : b) x = 0.0f;
            for (auto& a : ay) for (auto& b : a) for (auto& x : b) x = 0.0f;
        }

        // d samples ago. The whole samples and the fraction apart: (float) w - d would lose the fraction as w grows
        float at (const std::vector<float>& b, int base, int size, float d) const
        {
            const int di = (int) d;
            const float fr = d - (float) di;
            const int i = w - di;
            const float a = b[(size_t) (base + (i & (size - 1)))];
            return a + (b[(size_t) (base + ((i - 1) & (size - 1)))] - a) * fr;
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
            const double want = preDelay * sr;
            if (fresh) { extra = want; fresh = false; }
            else if (extra != want) { extra += (want - extra) * 0.0004; if (std::abs (want - extra) < 1.0e-3) extra = want; }
            pre[(size_t) (w & (psz - 1))] = inL;
            pre[(size_t) (psz + (w & (psz - 1)))] = inR;
            auto delayed = [&] (float d, float& l, float& r) { l = at (pre, 0, psz, d); r = at (pre, psz, psz, d); };
            if (extra > 0.0 && type != 2)
                delayed ((float) extra, inL, inR);

            if (type == 0)
            {
                // two springs, left and right
                const float cl = cdSpring;
                float o[2];
                for (int c = 0; c < 2; ++c)
                {
                    const float len = loopMs[c] * ms;
                    float y = at (spr, c * ssz, ssz, len);
                    o[c] = y;
                    sLp[c] += (y - sLp[c]) * cl;                    // damping
                    const float hp = cHp * (sHp[c] + sLp[c] - sHx[c]); // remove the low end the loop would pile up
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
                    delayed (18.0f * ms + (float) extra, inL, inR);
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
            w = (w + 1) & wMask;
        }
    };

    // One step down to half the rate and back up, for the reverb at 88.2 kHz and above (the voices' 47-tap low-pass each way)
    struct HalfRate
    {
        static constexpr int M = (T + 1) / 2;
        float in[2][2 * T] {}, out[2][2 * M] {};  // every value is stored twice, so a read never wraps
        int ip = 0, op = 0;
        bool second = true;
    };
    static constexpr int kMaxRvStages = 3;
    HalfRate rvHalf[kMaxRvStages];
    int rvStages = 0;

    void clearReverb()
    {
        rv.clear();
        for (auto& s : rvHalf) s = HalfRate();
    }

    void runReverb (int stage, float inL, float inR, float& outL, float& outR)
    {
        if (stage == 0)
        {
            rv.process (inL, inR, (int) q[pid::rvt], q[pid::rvd], q[pid::rvp], q[pid::rvn], q[pid::rvl], outL, outR);
            return;
        }
        constexpr int M = HalfRate::M;
        auto& s = rvHalf[stage - 1];
        s.in[0][s.ip] = s.in[0][s.ip + T] = inL;
        s.in[1][s.ip] = s.in[1][s.ip + T] = inR;
        s.ip = s.ip + 1 == T ? 0 : s.ip + 1;
        s.second = ! s.second;
        if (! s.second)
        {
            float l = 0.0f, r = 0.0f, wl, wr;
            for (int j = 0; j < T; ++j) { l += h[(size_t) j] * s.in[0][s.ip + j]; r += h[(size_t) j] * s.in[1][s.ip + j]; }
            runReverb (stage - 1, l, r, wl, wr);
            s.out[0][s.op] = s.out[0][s.op + M] = wl;
            s.out[1][s.op] = s.out[1][s.op + M] = wr;
            s.op = s.op + 1 == M ? 0 : s.op + 1;
        }
        // back up: the new value takes the even taps, the sample after it the odd ones
        float a = 0.0f, b = 0.0f;
        for (int j = s.second ? 1 : 0; j < M; ++j)
        {
            const float c = h[(size_t) (2 * j - (s.second ? 1 : 0))];
            a += c * s.out[0][s.op + j];
            b += c * s.out[1][s.op + j];
        }
        outL = 2.0f * a;
        outR = 2.0f * b;
    }

    struct Voice
    {
        int n = 60;
        float sn = 60;
        bool on = false, act = false;
        uint32_t age = 0;
        float vel = 1, p1 = 0, p2 = 0, p3 = 0, ps = 0;
        float ae = 0, fe = 0; int as = 0, fst = 0;
        float s1 = 0, s2 = 0, s3 = 0, s4 = 0, z1 = 0, z2 = 0, h1 = 0, h2 = 0;
        float dn[4] {}, tol[5] {};
        float pb = 0;                      // its own place in Poly (-1..1)
        float panPos = 0, detPos = 0;      // where it sits now (-1..1; Stereo Spread and Unison Detune scale them)
        float i1 = .001f, i2 = .001f, i3 = .001f, g = .1f, k = 0, R = 1, dg = 1;
        float ca = .01f, cd = .99f, cr = .99f, ca2 = .01f, cd2 = .99f, cr2 = .99f;
        float pw1 = .5f, pw2 = .5f;
        Smooth va, gl, gr, trem;           // gains: velocity, left, right, tremolo
        float panNow = 1.0e9f;             // the pan gl and gr were made for
        bool gliding = false;              // one of the gains is moving (or panic fades the voice)
        float lt = 0;                      // seconds since the note started (for the LFO delay)
        float nz = 0;                      // noise
        float fix = 0;                     // osc A with sync: the second half of the last jump's BLEP
        float kill = 1;                    // panic: fades to 0, then the voice is cleared
        bool dying = false;
        float touch = 0;                   // aftertouch as this voice follows it (stays where it is once the key is up)
        float lev = 1;                     // Stack: each of the voices on a note is softer
        bool ownPlace = true;              // alone on its note in Poly: see the pan in controlVoice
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
    double dts = 0;  // delay time in samples, as it is now (moves slowly to delayTarget)
    float f1 = 0, f2 = 0, h1L = 0, h1R = 0, wph1 = 0, wph2 = 0;
    static constexpr float kMaxDelay = 5.35f;  // 秒（Sync で長い拍を選んだとき）。44.1 / 48 kHz で 2^18 サンプルに収まる長さ
    int dCount = 0;  // samples written to the lines since the delay (re)started
    float tempo = 120.0f, delayTarget = 0, dHiCut = 0.35f, dLoCut = 0, wowDepth = 0;
    bool dLoCutOn = false, dOn = true;
    Reverb rv;
    bool rvOn = false;
    float dc[4] {};
    float bend = 0;
    Smooth wheel { 0, 0, 0 };  // mod wheel (follows every 8 samples)
    Smooth mixG;               // level of the 8 voices together (lower in Unison)
    int noiseCount = 0;
    bool newNoise = true;
    bool sus = false;
    std::vector<int> held = std::vector<int> (0);
    bool susp[128] {};
    // LFO: ph 0..1, v = its output, slightly smoothed
    struct Lfo { float ph = 0, v = 0, sh = 0; double cycle = -1.0e18; bool fresh = false; };
    Lfo lfo1, lfo2;
    double beat = 0;           // the song position at the next control(), while beatOn
    bool beatOn = false;
    double beatsPerSample() const { return (double) tempo / (60.0 * (double) sr); }
    float chTouch = 0, poly[128] {}, polyMax = 0, kt = 0.01f;
    bool polyForAll = false;
    float tuneA = 440.0f, tuneOct = 0.0f;
    float touch (float pressed, float wheelNow) const
    {
        const int source = (int) q[pid::tcs];  // Aftertouch / Mod Wheel / Both
        return source == 0 ? pressed : source == 1 ? wheelNow : std::max (pressed, wheelNow);
    }
    float touchTarget (const Voice& x) const { return touch (std::max (chTouch, polyForAll ? polyMax : poly[x.n]), wheel.v); }
    float lpv = 0, lfv = 0, lpwv = 0, lav = 0;
    uint32_t tick = 0, ageCounter = 0, rng = kSeed;
    int turn = 0;  // Poly: the voice whose turn it is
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
    float ks = 0.01f, kw = 0.03f, fadeShort = 0.002f, fadeLong = 0.001f;
    struct Fade { float w = 1.0f, target = 1.0f; bool flush = false; };  // flush: fade out, start again from silence (panic)
    Fade fdDrv, fdEq, fdPha, fdCho, fdDly, fdRev;
    Fade fdHpf;           // the high-pass in the voices: off, or on
    Fade fdByp;           // the filter bypass
    bool bypassFilter = false;

    // Empties what the sound passes through after the voices, except the long lines of the delay and the reverb
    void clearPath()
    {
        std::fill (std::begin (bl), std::end (bl), 0.0f);
        std::fill (std::begin (br), std::end (br), 0.0f);
        std::fill (std::begin (cb), std::end (cb), 0.0f);
        std::fill (std::begin (dc), std::end (dc), 0.0f);
        tubeZ[0] = tubeZ[1] = tiltZ[0] = tiltZ[1] = 0.0f;
        for (auto& b : eq) b.clear();
        phOn = false;
        c1 = c2 = f1 = f2 = h1L = h1R = 0.0f;
    }

    float hpW = 0.0f;     // shape (fdHpf.w)
    float byW = 0.0f;     // shape (fdByp.w)
    std::array<Fade*, 8> fades() { return { &fdDrv, &fdEq, &fdPha, &fdCho, &fdDly, &fdRev, &fdHpf, &fdByp }; }
    float dInG = 1.0f, rvInG = 1.0f;  // input fade-in of the delay / reverb when they start from silence

    static float shape (float w) { return w * w * (3.0f - 2.0f * w); }  // S-curve: no corner where a fade starts or ends

    // switches that change the sound at once (in the voices), and the effect switches that fade (updateFades)
    static bool isSwitch (int i)
    {
        using namespace pid;
        switch (i)
        {
            case o1w: case o1o: case o2w: case o2o: case o2s: case o2k: case sync: case o3w: case o3o: case ft: case fsm:
            case pmF: case pmPW: case pmC: case lw: case lwh: case vm: case dsy: case phS:
            case lsy: case l2w: case l2s: case tcs: case stk: return true;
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
        return i == fc || i == hpf || i == lr || i == dhc || i == dlc || i == rvl || i == eqMf || i == phR || i == o2hz || i == l2r;
    }

    void syncDiscrete()
    {
        for (int i : { pid::o1w, pid::o1o, pid::o2w, pid::o2o, pid::o2s, pid::o2k, pid::sync, pid::o3w, pid::o3o, pid::ft, pid::fsm,
                       pid::pmF, pid::pmPW, pid::pmC, pid::lw, pid::lwh, pid::dsy, pid::phS,
                       pid::lsy, pid::l2w, pid::l2s, pid::tcs, pid::stk })
            q[i] = p[i];
        if (q[pid::sync] < 0.5f)
            for (auto& x : v) x.fix = 0.0f;
        if (q[pid::vm] != p[pid::vm]) { q[pid::vm] = p[pid::vm]; regroup(); }
    }

    float mixGain() const { return (int) q[pid::vm] == 1 ? 0.24f : 0.36f; }

    // Where voice j of cnt sits: Unison spreads its voices in pitch and across the stereo field, Mono is in the middle,
    // Poly (j < 0) uses each voice's own place
    static void place (Voice& x, int j, int cnt)
    {
        x.detPos = x.panPos = j >= 0 && cnt > 1 ? ((float) j / (float) (cnt - 1)) * 2.0f - 1.0f : 0.0f;
        if (j < 0) x.panPos = x.pb;
        x.ownPlace = j < 0;
        x.lev = 1.0f;
    }

    // Voice Mode changed while notes sound (also by choosing another voice): the newest key goes on without a new attack,
    // and every voice the new mode does not use is let go. Without this they would hang: their key-up looks elsewhere
    void regroup()
    {
        const int mode = (int) q[pid::vm], cnt = mode == 1 ? N : 1;
        mixG.t = mixGain();
        if (mode == 0)
        {
            for (int j = 1; j < N; ++j) if (v[(size_t) j].on) release (v[(size_t) j]);
            place (v[0], -1, N);
            return;
        }
        if (held.empty())
        {
            for (auto& x : v) if (x.on) release (x);
            return;
        }
        const int n = held.back();
        if (! (v[0].on && v[0].n == n))
            for (int j = 1; j < N; ++j)
                if (v[(size_t) j].on && v[(size_t) j].n == n)
                {
                    std::swap (v[0], v[(size_t) j]);
                    std::swap (v[0].pb, v[(size_t) j].pb);  // the place belongs to the slot, not to the note
                    break;
                }
        for (int j = 0; j < cnt; ++j)
        {
            auto& x = v[(size_t) j];
            place (x, j, cnt);
            if (! x.on || x.n != n) trig (x, n, v[0].vel, ! x.on);
        }
        for (int j = cnt; j < N; ++j) if (v[(size_t) j].on) release (v[(size_t) j]);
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
            if ((change || f.flush) && f.w > 0.0f)
                f.target = 0.0f;
            else
            {
                if (change || f.flush)
                {
                    if (cfgId == pid::dmd) dOn = false;   // the lines were filled the other way: start again from silence
                    if (cfgId == pid::rvt) rvOn = false;
                }
                if (change) q[cfgId] = p[cfgId];
                f.flush = false;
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

        fdByp.target = bypassFilter ? 1.0f : 0.0f;

        // the high-pass fades in and out as well; while it is off, its state stays empty for the next time
        fdHpf.target = q[pid::hpf] > 20.5f ? 1.0f : 0.0f;
        if (fdHpf.w == 0.0f && fdHpf.target == 0.0f)
            for (auto& x : v) x.h1 = x.h2 = 0.0f;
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

    // The same waves without the BLEPs
    static float plainWave (float ph, int w, float pw)
    {
        const float saw = 2.0f * ph - 1.0f, pulse = ph < pw ? 1.0f : -1.0f;
        return w == 0 ? saw : w == 1 ? pulse : w == 3 ? 0.5f * (pulse + saw) : wave (ph, 0.0f, w, pw);
    }

    // Osc A with hard sync: a polyBLEP of the right height for every jump between this sample and the next one, its own
    // edges and the restart by osc B ("restart": it comes d samples from now, 0..1). One half goes here, the other in the next sample
    static float syncedWave (Voice& x, float inc, int w, float pw, bool restart, float d)
    {
        float y = plainWave (x.p1, w, pw) + x.fix;
        x.fix = 0.0f;
        auto jump = [&] (float t, float height)
        {
            y += 0.5f * height * (1.0f - t) * (1.0f - t);
            x.fix -= 0.5f * height * t * t;
        };
        const float end = restart ? d : 1.0f;
        if (w == 0 || w == 1)
            if (const float t = (1.0f - x.p1) / inc; t <= end) jump (t, w == 0 ? -2.0f : 2.0f);  // (saw + pulse: the two cancel)
        if (w == 1 || w == 3)
            if (const float t = (pw - x.p1 + (x.p1 < pw ? 0.0f : 1.0f)) / inc; t <= end) jump (t, w == 1 ? -2.0f : -1.0f);
        if (restart)
        {
            float ph = x.p1 + inc * d;
            ph -= std::floor (ph);
            jump (d, plainWave (0.0f, w, pw) - plainWave (ph, w, pw));
        }
        return y;
    }

    // Long delay line: the whole samples and the fraction apart, so the fraction stays exact however far the write
    // position has run (pos = w - d in float loses it once w is large)
    static float rdLong (const float* b, int w, double d, int mask)
    {
        const int di = (int) d;
        const float f = (float) (d - di);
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

    // Where the voices sit in Poly, evenly from left (-7) to right (7). They take turns, so the order counts: notes one after
    // another change sides, and four in a row (a chord) balance around the middle, about as wide wherever the turn is
    static constexpr float kPlaces[N] { -1, 5, -7, 3, -3, 7, -5, 1 };

    void initVoice (Voice& x, int i)
    {
        x = Voice();
        x.p1 = rnd01(); x.p2 = rnd01(); x.p3 = rnd01();
        for (auto& t : x.tol) t = rnd();
        x.pb = kPlaces[i] / 7.0f;
        x.panPos = x.pb;
    }

    void removeHeld (int n) { held.erase (std::remove (held.begin(), held.end(), n), held.end()); }

    void trig (Voice& x, int n, float vel, bool retrig)
    {
        if (! x.act || q[pid::gl] <= 0.0005f) x.sn = (float) n;
        x.n = n; x.vel = vel; x.age = ++ageCounter; x.on = true;
        if (retrig) { x.as = 1; x.fst = 1; x.lt = 0; }
        if (x.dying) { x.ae *= shape (x.kill); x.kill = 1.0f; x.dying = false; }  // a note right after panic
        const bool silent = ! x.act || x.ae < 1.0e-3f;
        x.act = true;
        if (silent) x.touch = touchTarget (x);
        controlVoice (x);
        // velocity and pan start at the new note's values, unless the voice is still sounding: then they glide there
        if (silent) { x.va.jump (x.va.t); x.gl.jump (x.gl.t); x.gr.jump (x.gr.t); x.trem.jump (x.trem.t); x.gliding = false; }
    }

    // every sample, for each voice whose gains move
    void glideVoice (Voice& x)
    {
        x.va.step (ks); x.gl.step (ks); x.gr.step (ks); x.trem.step (ks);
        x.gliding = x.dying || x.va.moving() || x.gl.moving() || x.gr.moving() || x.trem.moving();
        if (x.dying)
        {
            x.kill -= fadeShort;
            if (x.kill <= 0.0f) stop (x);
        }
    }

    static void stop (Voice& x)
    {
        x.on = x.act = x.dying = x.gliding = false;
        x.kill = 1.0f;
        x.ae = x.fe = 0.0f; x.as = x.fst = 0;
        x.s1 = x.s2 = x.s3 = x.s4 = x.z1 = x.z2 = x.h1 = x.h2 = 0.0f;
    }

    static void release (Voice& x) { x.on = false; x.as = 3; x.fst = 3; }

    void updateDelayTime() { delayTarget = delaySeconds ((int) q[pid::dsy], q[pid::dt], tempo) * sr; }

    void control()
    {
        const float dt = 8.0f / sr;
        findMoving();
        updateFades();
        wheel.step (kw);
        mixG.t = mixGain();
        // delay: time and the feedback filters
        {
            updateDelayTime();
            // 初期値（3291 Hz）は、前の固定の係数 0.35 そのもの（48 kHz まで。それより上では同じ明るさになる係数）
            dHiCut = std::abs (q[pid::dhc] - 3291.0f) < 0.5f ? rt.dlyLp : 1.0f - std::exp (-2.0f * pi * q[pid::dhc] / sr);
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
        runLfo (lfo1, (int) q[pid::lw], q[pid::lr], (int) q[pid::lsy], dt);
        runLfo (lfo2, (int) q[pid::l2w], q[pid::l2r], (int) q[pid::l2s], dt);
        if (beatOn) beat += 8.0 * beatsPerSample();
        const float L = lfo1.v * (q[pid::lwh] > 0.5f ? wheel.v : 1.0f);
        lpv = L * q[pid::lp] * q[pid::lp] * 12.0f;
        lfv = L * q[pid::lf] * 4.0f;
        lpwv = L * q[pid::lpw];
        lav = L;
        for (auto& x : v) if (x.act) { x.lt += dt; controlVoice (x); }
        hg = std::tan (pi * std::min (q[pid::hpf], fs * 0.42f) / fs);
        hk = 1.0f / (1.0f + 1.41421356f * hg + hg * hg);
    }

    void runLfo (Lfo& o, int shape, float rate, int sync, float dt)
    {
        bool wrapped = false;
        const float beats = lfoBeats (sync);
        if (sync > 0 && beatOn)
        {
            const double pos = beat / beats, cycle = std::floor (pos);
            o.ph = std::min ((float) (pos - cycle), 0.999999f);
            // a new cycle; not when the host's position only steps back by a sample or two
            if (cycle != o.cycle && ! (cycle == o.cycle - 1.0 && o.ph > 0.99f)) { o.cycle = cycle; wrapped = true; }
        }
        else
        {
            o.ph += (sync > 0 ? tempo / (60.0f * beats) : rate) * dt;
            if (o.ph >= 1.0f) { o.ph -= 1.0f; wrapped = true; }
            o.cycle = -1.0e18;
        }
        wrapped |= o.fresh;
        o.fresh = false;
        float l;
        switch (shape)
        {
            case 0: l = 1.0f - 4.0f * std::abs (o.ph - 0.5f); break;
            case 1: l = std::sin (2.0f * pi * o.ph); break;
            case 2: l = 1.0f - 2.0f * o.ph; break;
            case 3: l = o.ph < 0.5f ? 1.0f : -1.0f; break;
            default: if (wrapped) o.sh = rnd(); l = o.sh; break;
        }
        o.v += (l - o.v) * 0.35f;
    }

    void controlVoice (Voice& x)
    {
        const float vin = q[pid::vin];
        if (! (std::abs (x.s4) + std::abs (x.z1) + std::abs (x.z2) + std::abs (x.h2) < 1e4f)) x.s1 = x.s2 = x.s3 = x.s4 = x.z1 = x.z2 = x.h1 = x.h2 = 0;
        if (q[pid::gl] > 0.0005f) x.sn += ((float) x.n - x.sn) * (1.0f - std::exp (-8.0f / (q[pid::gl] * sr)));
        else x.sn = (float) x.n;
        for (auto& d : x.dn) d += (rnd() * rt.driftIn - d) * rt.drift;

        // LFO delay: each voice's modulation fades in over "ldl" seconds from its note-on
        const float fade = q[pid::ldl] > 0.001f ? std::min (1.0f, x.lt / q[pid::ldl]) : 1.0f;
        // Aftertouch: once the key is up, the tail keeps the last touch
        if (x.on) x.touch += (touchTarget (x) - x.touch) * kt;
        // level: tremolo from both LFOs, and up to +12 dB from touch
        x.trem.t = (1.0f - q[pid::la] * fade * (0.5f - 0.5f * lav)) * (1.0f - q[pid::l2a] * (0.5f - 0.5f * lfo2.v)) * (1.0f + 3.0f * q[pid::tcl] * x.touch);
        const float vibrato = lfo2.v * q[pid::l2p] * q[pid::l2p] * 12.0f + lfo1.v * x.touch * q[pid::tcv] * q[pid::tcv] * 2.0f;

        const float c = vin * 3.5f;
        const float base = x.sn + bend * q[pid::pb] + x.detPos * q[pid::ud] * 0.35f + lpv * fade + vibrato;
        const float pe = q[pid::pmF] > 0.5f ? q[pid::pmFe] * x.fe * 24.0f : 0.0f;
        const float n1 = base + (q[pid::o1o] - 2) * 12 + pe + x.dn[0] * c + x.tol[0] * vin * 0.06f;
        const float n2 = base + (q[pid::o2o] - 2) * 12 + q[pid::o2s] + q[pid::o2f] / 100.0f + x.dn[1] * c + x.tol[1] * vin * 0.06f;
        const float n3 = base + (q[pid::o3o] - 2) * 12 + q[pid::o3f] / 100.0f + x.dn[2] * c + x.tol[2] * vin * 0.06f;
        auto inc = [this] (float nn) { return std::min (tuneA * std::exp2 ((nn - 69.0f) / 12.0f) / fs, 0.45f); };
        x.i1 = inc (n1); x.i2 = inc (n2); x.i3 = inc (n3);
        // Osc B off the keyboard: no bend, glide, LFO or detune either, only the voice's own tolerance and drift
        if (q[pid::o2k] < 0.5f) x.i2 = q[pid::o2hz] * std::exp2 ((x.dn[1] * c + x.tol[1] * vin * 0.06f) / 12.0f) / fs;

        const float vf = 1.0f - q[pid::fvel] + q[pid::fvel] * x.vel;
        const float oc = std::log2 (q[pid::fc]) + q[pid::fenv] * x.fe * 8.0f * vf + q[pid::fkey] * (x.sn - 60.0f) / 12.0f + lfv * fade
                       + (q[pid::pmC] > 0.5f ? q[pid::pmFe] * x.fe * 5.0f : 0.0f) + x.tol[3] * vin * 0.2f + x.dn[3] * vin * 0.4f
                       + lfo2.v * q[pid::l2f] * 4.0f + x.touch * q[pid::tcf] * 5.0f + q[pid::fkey] * tuneOct;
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
        const float pwm2 = lfo2.v * q[pid::l2pw] * 0.45f;
        x.pw1 = cl (q[pid::o1pw] + lpwv * fade * 0.45f + pwm2 + (q[pid::pmPW] > 0.5f ? q[pid::pmFe] * x.fe * 0.45f : 0.0f));
        x.pw2 = cl (q[pid::o2pw] + lpwv * fade * 0.45f + pwm2);
        x.va.t = (1.0f - q[pid::avel] + q[pid::avel] * x.vel) * x.lev;
        // Unison and Stack: all places at once, as wide as Stereo Spread says. Poly: each note is heard at a place of its own, and the ear is
        // finer there, so the knob opens slowly (its square): 50% moves a note by up to 3.5 dB, 100% all the way to one side
        const float spread = x.ownPlace ? q[pid::spr] * q[pid::spr] : q[pid::spr];
        const float pan = std::clamp (x.panPos * spread, -1.0f, 1.0f);
        if (pan != x.panNow)
        {
            const float a = (pan + 1.0f) * pi * 0.25f;
            x.gl.t = std::cos (a); x.gr.t = std::sin (a);
            x.panNow = pan;
        }
        x.gliding = x.dying || x.va.moving() || x.gl.moving() || x.gr.moving() || x.trem.moving();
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
        const float raw = g * hp + band, sat = th (raw * 0.5f) * 2.0f;
        x.z1 = rt.semSat < 1.0f ? raw + (sat - raw) * rt.semSat : sat;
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

        float i1 = x.i1, pw1 = x.pw1;
        const float pmO2 = q[pid::pmO2];
        if (pmO2 > 0.0f)
        {
            if (q[pid::pmF] > 0.5f) i1 = std::min (std::abs (i1 * (1.0f + pmO2 * o2 * 1.8f)), 0.45f);
            if (q[pid::pmPW] > 0.5f) pw1 = std::clamp (pw1 + pmO2 * o2 * 0.45f, 0.02f, 0.98f);
        }

        // Sync restarts osc A with every cycle of osc B, so B sets the pitch. The sub is half of what is heard
        const bool sync = q[pid::sync] > 0.5f;
        const float is = (sync ? i2 : i1) * 0.5f;
        const float o1 = sync ? syncedWave (x, i1, (int) q[pid::o1w], pw1, synced, 1.0f - x.p2 / i2) : wave (x.p1, i1, (int) q[pid::o1w], pw1);
        const float sb = wave (x.ps, is, 1, 0.5f);
        x.p1 += i1; x.ps += is;
        if (x.p1 >= 1.0f) x.p1 -= 1.0f;
        if (x.ps >= 1.0f) x.ps -= 1.0f;
        if (synced && sync) { x.p1 = (x.p2 / i2) * i1; x.p1 -= std::floor (x.p1); }

        const int w3 = (int) q[pid::o3w];
        const float o3 = wave (x.p3, x.i3, w3 == 3 ? 4 : w3, 0.5f);
        x.p3 += x.i3; if (x.p3 >= 1.0f) x.p3 -= 1.0f;

        if (newNoise) x.nz = rnd();
        const float nz = x.nz;
        float in = (o1 * q[pid::o1l] + o2 * q[pid::o2l] + o3 * q[pid::o3l] + o1 * o2 * q[pid::ring] + sb * q[pid::sub] + nz * q[pid::noise]) * 0.55f * x.dg + nz * 1e-6f;

        const float dry = in;

        if (hpW > 0.0f)
        {
            // 2-pole TPT state-variable high-pass, Q 0.707
            const float hp = (in - (1.41421356f + hg) * x.h1 - x.h2) * hk;
            const float hb = hg * hp + x.h1;
            x.h1 = hg * hp + hb;
            const float hl = hg * hb + x.h2;
            x.h2 = hg * hb + hl;
            in = hpW < 1.0f ? in + (hp - in) * hpW : hp;
        }

        float g = x.g;
        if (pmO2 > 0.0f && q[pid::pmC] > 0.5f) g *= 1.0f + pmO2 * o2 * 0.85f;

        const int ft = (int) q[pid::ft];
        float y;
        if (ft < 2) y = ladder (x, in, g, ft);
        else if (ft == 2) y = th (sem (x, in, g));
        else y = ladder (x, sem (x, in, g), g, 0);
        if (byW > 0.0f) y += (th (dry) - y) * byW;
        y = y * x.ae * x.va.v * x.trem.v;
        return x.dying ? y * shape (x.kill) : y;
    }
};

} // namespace df8
