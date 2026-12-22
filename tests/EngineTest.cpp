// Offline engine check: renders each filter model and voice mode, reports peak/RMS/NaN and CPU speed.
#include "../Source/SynthEngine.h"
#include "../Source/Arpeggiator.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <initializer_list>
#include <utility>
#include <cstdio>
#include <vector>

// アルペジエーター: 決めた時刻に決めた音を鳴らす・止めるか
struct ArpEv { long t; bool on; int n; };

struct ArpRun
{
    df8::Arpeggiator arp;
    df8::Arpeggiator::Settings s;
    std::vector<ArpEv> ev;
    long now = 0;
    ArpRun() { arp.prepare (48000.0); s.bpm = 120.0; s.stepBeats = 0.25; }  // 1 拍 = 6000 サンプル
    void run (long len, double ppq = std::numeric_limits<double>::quiet_NaN(), int blk = 256)
    {
        for (long done = 0; done < len;)
        {
            const int n = (int) std::min<long> (blk, len - done);
            const double p = std::isfinite (ppq) ? ppq + (double) (now - start) / 48000.0 * 2.0 : ppq;  // 120 BPM
            arp.beginBlock (s, p);
            const long base = now;
            arp.advance (n, [&] (int off, bool on, int note, float) { ev.push_back ({ base + off, on, note }); });
            now += n;
            done += n;
        }
    }
    long start = 0;
    std::vector<int> ons() const { std::vector<int> v; for (auto& e : ev) if (e.on) v.push_back (e.n); return v; }
    std::vector<long> onTimes() const { std::vector<long> v; for (auto& e : ev) if (e.on) v.push_back (e.t); return v; }
};

static void arpDump (const ArpRun& r)
{
    for (auto& e : r.ev) std::printf ("  %ld %s %d\n", e.t, e.on ? "on" : "off", e.n);
}

static bool arpCheck (const char* name, bool pass)
{
    std::printf ("arp: %-40s %s\n", name, pass ? "ok" : "FAIL");
    return pass;
}

static bool arpTests()
{
    using A = df8::Arpeggiator;
    bool ok = true;
    {
        ArpRun r;
        r.run (100);
        for (int n : { 64, 60, 67 }) r.arp.keyDown (n, 1.0f);
        r.ev.clear();
        r.run (6000 * 6);
        ok &= arpCheck ("Up order", r.ons() == std::vector<int> { 60, 64, 67, 60, 64, 67 });
        ok &= arpCheck ("Steps every 6000 samples from the key", r.onTimes() == std::vector<long> { 100, 6100, 12100, 18100, 24100, 30100 });
        bool gate = r.ev.size() >= 2 && ! r.ev[1].on && r.ev[1].n == 60 && r.ev[1].t == 3100;
        ok &= arpCheck ("Gate 50% stops after half a step", gate);
        for (int n : { 60, 64, 67 }) r.arp.keyUp (n);
        r.ev.clear();
        r.run (12000);
        ok &= arpCheck ("Stops when the keys are released", r.ons().empty());
        r.arp.keyDown (62, 1.0f);  // 押し直したら、すぐ鳴る（前に止まった拍から数え続けない）
        r.ev.clear();
        r.run (6000 * 2);
        const long again = r.now - 6000 * 2;
        ok &= arpCheck ("Starts again at once when pressed again", r.onTimes() == std::vector<long> { again, again + 6000 });
    }
    {
        ArpRun r;
        r.s.octaves = 2;
        r.arp.beginBlock (r.s, std::numeric_limits<double>::quiet_NaN());
        for (int n : { 60, 64, 67 }) r.arp.keyDown (n, 1.0f);
        r.run (6000 * 7);
        ok &= arpCheck ("Two octaves", r.ons() == std::vector<int> { 60, 64, 67, 72, 76, 79, 60 });
    }
    {
        ArpRun r;
        r.s.mode = A::UpDown;
        for (int n : { 60, 64, 67 }) r.arp.keyDown (n, 1.0f);
        r.run (6000 * 6);
        ok &= arpCheck ("Up/Down", r.ons() == std::vector<int> { 60, 64, 67, 64, 60, 64 });
        ArpRun d;
        d.s.mode = A::Played;
        for (int n : { 67, 60, 64 }) d.arp.keyDown (n, 1.0f);
        d.run (6000 * 3);
        ok &= arpCheck ("Played order", d.ons() == std::vector<int> { 67, 60, 64 });
        if (d.ons() != std::vector<int> { 67, 60, 64 }) arpDump (d);
    }
    {
        ArpRun r;
        r.s.length = 3;
        r.s.steps[1].play = false;
        r.s.steps[2].oct = 1;
        for (int n : { 60, 64, 67 }) r.arp.keyDown (n, 1.0f);
        r.run (6000 * 6);
        ok &= arpCheck ("Length 3 with a rest and an octave", r.ons() == std::vector<int> { 60, 76, 67, 72 }
                                                                && r.onTimes() == std::vector<long> { 0, 12000, 18000, 30000 });
    }
    {
        ArpRun r;
        r.s.steps[0].gate = 1.0f;  // Tie
        for (int n : { 60, 64 }) r.arp.keyDown (n, 1.0f);
        r.run (6000 + 10);
        // 6000 で 64 を鳴らしてから 60 を止める（レガート）
        bool legato = false;
        for (size_t i = 0; i + 1 < r.ev.size(); ++i)
            if (r.ev[i].on && r.ev[i].n == 64 && r.ev[i].t == 6000 && ! r.ev[i + 1].on && r.ev[i + 1].n == 60 && r.ev[i + 1].t == 6000)
                legato = true;
        ok &= arpCheck ("Tie: next note before the old one stops", legato);
    }
    {
        ArpRun r;
        r.s.latch = true;
        r.arp.beginBlock (r.s, std::numeric_limits<double>::quiet_NaN());
        for (int n : { 60, 64 }) r.arp.keyDown (n, 1.0f);
        r.run (3000);
        for (int n : { 60, 64 }) r.arp.keyUp (n);
        r.ev.clear();
        r.run (12000);
        ok &= arpCheck ("Latch keeps playing", r.ons() == std::vector<int> { 64, 60 });
        r.arp.keyDown (48, 1.0f);
        r.ev.clear();
        r.run (12000);
        ok &= arpCheck ("Latch: a new key replaces the chord", r.ons() == std::vector<int> { 48, 48 });
    }
    {
        ArpRun r;  // DAW の再生中: 拍の位置に合わせる（ppq 0.1 = 0.4 拍目 → 次の拍は 3600 サンプル後）
        r.arp.beginBlock (r.s, 0.1);
        for (int n : { 60 }) r.arp.keyDown (n, 1.0f);
        r.run (6000 * 2, 0.1, 400);
        ok &= arpCheck ("Host sync: waits for the next step", r.onTimes() == std::vector<long> { 3600, 9600 });
        if (r.onTimes() != std::vector<long> { 3600, 9600 }) arpDump (r);
    }
    {
        ArpRun r;
        r.s.swing = 1.0f;  // 裏の拍を半拍遅らせる
        r.arp.keyDown (60, 1.0f);
        r.run (6000 * 3);
        ok &= arpCheck ("Swing delays every second step", r.onTimes() == std::vector<long> { 0, 9000, 12000 });
    }
    {
        // 鳴らした音は全部止まる（ブロックの大きさが違っても）
        ArpRun r;
        r.s.mode = A::Random;
        r.s.octaves = 3;
        for (int k = 0; k < A::kSteps; ++k) r.s.steps[k].gate = k % 5 == 0 ? 1.0f : 0.1f + 0.03f * (float) k;
        r.s.length = 7;
        for (int n : { 50, 57, 62, 65 }) r.arp.keyDown (n, 0.8f);
        r.run (48000 * 2, std::numeric_limits<double>::quiet_NaN(), 97);
        for (int n : { 50, 57, 62, 65 }) r.arp.keyUp (n);
        r.run (48000);
        int balance[128] {};
        bool good = true;
        for (auto& e : r.ev)
        {
            balance[e.n] += e.on ? 1 : -1;
            good &= balance[e.n] >= 0 && balance[e.n] <= 1;
        }
        for (int b : balance) good &= b == 0;
        ok &= arpCheck ("Every note is released exactly once", good && r.ev.size() > 20);
    }
    return ok;
}

static const float defs[pid::NUM] = {
    0,2,.5f,.8f,0, 0,2,0,7,.5f,.6f,0, 0,1,-5,0,0,0,
    0,0,1400,.2f,.3f,.4f,.5f,.3f,0,20, .003f,.45f,.3f,.4f, .003f,.5f,.8f,.35f,.5f,
    0,0,0,0,0, 0,0,5,0,0,0,0,0, 0,.3f,0,.35f,.5f,2, 0,.1f,.35f,.35f,0, 1,2,0, .7f,
    0,0,3291,20,0, 0,0,20, 1,1,1,1,
    0,0,1000,0, 0,0,.5f,.7f,.3f,.5f, 0,0,
    0,0, 0,1,.5f };  // EQ・フェイザー（初期値はオフ）、ドライブの Type・Tone、コーラスの Rate・Depth・Mix  // ディレイ・リバーブの追加分とエフェクトのオン / オフ

struct Case { const char* name; std::initializer_list<std::pair<int, float>> v; };

// つまみ・スイッチを鳴らしながら変えても段差（プチッ）が出ないか。暗い持続音（いちばん目立つ）で、変えてからの 0.45 秒の
// 2 階差分の山を、変える前・落ち着いた後の山と比べる（+6 dB を超えたら失敗）。そのあと値がきちんと設定に落ち着くか
static bool smoothTests()
{
    using namespace pid;
    using PV = std::initializer_list<std::pair<int, float>>;
    struct Case { const char* name; PV base; PV change; };
    const Case cases[] = {
        { "volume jump",              { {vol,.2f} }, { {vol,1} } },
        { "drive on",                 { {drv,.4f},{fxDrv,0} }, { {fxDrv,1} } },
        { "drive type soft -> tube",  { {drv,.4f} }, { {drt,1} } },
        { "drive tone jump",          { {drv,.4f},{drn,-1} }, { {drn,1} } },
        { "eq on",                    { {eqLo,12},{eqMid,-12},{eqHi,12} }, { {fxEq,1} } },
        { "eq mid freq jump",         { {fxEq,1},{eqMid,12},{eqMf,200} }, { {eqMf,8000} } },
        { "phaser stages 4 -> 8",     { {fxPha,1},{phSt,0} }, { {phSt,2} } },
        { "chorus I+II -> ensemble",  { {cho,3} }, { {cho,4} } },
        { "chorus mix jump",          { {cho,3},{chM,0} }, { {chM,1} } },
        { "delay off",                { {dmx,.5f},{dfb,.6f},{dt,.3f} }, { {fxDly,0} } },
        { "delay mode stereo -> mono",{ {dmx,.5f},{dfb,.6f},{dt,.3f},{dmd,1} }, { {dmd,2} } },
        { "delay mix jump",           { {dmx,0},{dfb,.6f},{dt,.3f} }, { {dmx,1} } },
        { "reverb on",                { {rvm,.5f},{fxRev,0} }, { {fxRev,1} } },
        { "reverb plate -> hall",     { {rvm,.5f},{rvt,1} }, { {rvt,2} } },
        { "reverb mix jump",          { {rvm,0} }, { {rvm,1} } },
        { "program change",           { {drv,.1f},{dmx,.3f},{rvm,.25f},{cho,3} },
                                      { {drv,.6f},{drt,1},{dmx,.5f},{dmd,1},{rvm,.5f},{rvt,1},{cho,4},{fxEq,1},{eqLo,4},{eqHi,-3},{vol,.5f},{fr,.4f},{o2l,.2f} } },
    };
    const double sr = 48000;
    const int B = 512, t0 = B * 300, len = t0 + B * 200;
    std::vector<float> L ((size_t) len), R ((size_t) len);
    bool ok = true;
    for (const auto& c : cases)
    {
        df8::Engine e;
        for (int i = 0; i < NUM; ++i) e.p[i] = defs[i];
        e.p[fc] = 250; e.p[fr] = 0; e.p[fenv] = 0; e.p[aa] = .05f; e.p[as] = 1; e.p[vin] = 0;
        for (auto [k, v] : c.base) e.p[k] = v;
        e.prepare (sr);
        for (int n : { 48, 55, 60, 64 }) e.noteOn (n, .8f);
        for (int pos = 0; pos < len; pos += B)
        {
            if (pos == t0) for (auto [k, v] : c.change) e.p[k] = v;
            e.render (L.data() + pos, R.data() + pos, B);
        }
        auto peak = [&] (int a, int b)
        {
            float m = 0;
            for (int i = a; i < b; ++i)
                m = std::max ({ m, std::abs (L[(size_t) i] - 2 * L[(size_t) i - 1] + L[(size_t) i - 2]),
                                   std::abs (R[(size_t) i] - 2 * R[(size_t) i - 1] + R[(size_t) i - 2]) });
            return m;
        };
        const float steady = std::max (peak (t0 - (int) sr / 2, t0), peak (t0 + (int) sr / 2, t0 + (int) sr));
        const double db = 20.0 * std::log10 (peak (t0, t0 + (int) (sr * 0.45)) / steady);
        const bool pass = db < 6.0 && e.isSettled();
        ok &= pass;
        std::printf ("smooth: %-26s %+6.1f dB  %s  %s\n", c.name, db, e.isSettled() ? "settled" : "STILL MOVING", pass ? "ok" : "FAIL");
    }
    return ok;
}

int main()
{
    using namespace pid;
    const Case cases[] = {
        { "ladder24 chord", {} },
        { "ladder12 self-osc", { {ft,1},{fr,1.f},{fc,800} } },
        { "SEM morph notch", { {ft,2},{fmo,.5f},{fr,.6f} } },
        { "SEM band", { {ft,2},{fsm,1},{fr,.9f} } },
        { "SEM>ladder", { {ft,3},{fr,.7f},{fdr,1} } },
        { "polymod FM+sync", { {pmO2,1},{pmF,1},{pmC,1},{pmFe,1},{sync,1},{pmPW,1} } },
        { "unison drive chorus delay", { {vm,1},{drv,1},{cho,3},{dmx,1},{dfb,.95f},{fdr,1} } },
        { "mono glide", { {vm,2},{gl,.3f} } },
        { "ring mod", { {ring,1},{o2s,5},{o2f,23},{o1l,0},{o2l,0} } },
        { "ensemble", { {cho,4},{aa,.3f} } },
        { "hpf 800 Hz", { {hpf,800},{o1o,0},{sub,1} } },
        { "lfo delay + tremolo", { {lw,1},{lr,6},{lp,.3f},{lf,.3f},{lpw,.4f},{ldl,.8f},{la,1} } },
        { "spring reverb", { {rvt,0},{rvd,4},{rvm,1} } },
        { "plate reverb", { {rvt,1},{rvd,10},{rvm,1} } },
        { "hall reverb", { {rvt,2},{rvd,10},{rvm,1},{dmx,1},{dfb,.95f} } },
        { "delay stereo sync wow", { {dmd,1},{dsy,8},{dfb,.95f},{dmx,1},{dwo,1},{dhc,12000},{dlc,400} } },
        { "delay mono 1/4D", { {dmd,2},{dsy,10},{dfb,.95f},{dmx,1},{dhc,500},{dlc,2000} } },
        { "hall pre-delay tone locut", { {rvt,2},{rvd,10},{rvm,1},{rvp,.25f},{rvn,1},{rvl,1000} } },
        { "spring pre-delay dark", { {rvt,0},{rvd,10},{rvm,1},{rvp,.1f},{rvn,-1} } },
        { "plate pre-delay bright", { {rvt,1},{rvd,10},{rvm,1},{rvp,.05f},{rvn,1},{dmx,1},{dfb,.95f} } },
        { "eq +12 / -12 / +12", { {fxEq,1},{eqLo,12},{eqMid,-12},{eqMf,300},{eqHi,12} } },
        { "eq boost everything", { {fxEq,1},{eqLo,12},{eqMid,12},{eqMf,3000},{eqHi,12},{drv,1} } },
        { "phaser 8 stage fb .9", { {fxPha,1},{phSt,2},{phF,.9f},{phD,1},{phM,1},{phR,10} } },
        { "phaser 4 stage sync", { {fxPha,1},{phS,3},{phD,.5f},{phM,.5f},{cho,4} } },
        { "drive tube dark", { {drv,1},{drt,1},{drn,-1} } },
        { "drive fuzz bright", { {drv,1},{drt,2},{drn,1},{o1o,0},{sub,1} } },
        { "chorus I+II fast deep wet", { {cho,3},{chR,1},{chD,2},{chM,1} } },
        { "ensemble slow deep", { {cho,4},{chR,-1},{chD,2},{chM,.8f} } },
        { "chorus II dry only", { {cho,2},{chM,0},{chD,0} } },
        { "all effects off", { {fxDrv,0},{fxCho,0},{fxDly,0},{fxRev,0},{drv,1},{cho,3},{dmx,1},{rvm,1} } },
    };
    const double sr = 48000;
    const int len = 48000 * 2, blk = 256;
    static float L[256], R[256];
    double totalSec = 0, renderedSec = 0;
    bool ok = true;
    for (const auto& c : cases)
    {
        df8::Engine e;
        for (int i = 0; i < NUM; ++i) e.p[i] = defs[i];
        for (auto [k, v] : c.v) e.p[k] = v;
        e.prepare (sr);
        double peak = 0, sum = 0; long nan = 0;
        auto t0 = std::chrono::high_resolution_clock::now();
        for (int pos = 0; pos < len; pos += blk)
        {
            if (pos == 0) for (int n : { 48, 55, 60, 64, 67, 71, 74, 79 }) e.noteOn (n, 0.9f);
            if (pos == len / 4) { e.noteOff (60); e.noteOn (36, 1.0f); }
            if (pos == len / 2) for (int n = 0; n < 128; ++n) e.noteOff (n);
            e.render (L, R, blk);
            for (int i = 0; i < blk; ++i)
            {
                if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) ++nan;
                peak = std::max (peak, (double) std::max (std::abs (L[i]), std::abs (R[i])));
                sum += L[i] * L[i];
            }
        }
        const double dt = std::chrono::duration<double> (std::chrono::high_resolution_clock::now() - t0).count();
        totalSec += dt; renderedSec += len / sr;
        const double rms = std::sqrt (sum / len);
        const bool pass = nan == 0 && peak > 0.01 && peak <= 1.0;
        ok &= pass;
        std::printf ("%-28s peak %.3f  rms %.3f  nan %ld  %s\n", c.name, peak, rms, nan, pass ? "ok" : "FAIL");
    }
    std::printf ("8 voices, 2x oversampled: %.1fx realtime on one core\n", renderedSec / totalSec);
    ok &= arpTests();
    ok &= smoothTests();
    return ok ? 0 : 1;
}
