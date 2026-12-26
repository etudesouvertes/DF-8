// Offline engine check: renders each filter model and voice mode, reports peak/RMS/NaN and CPU speed.
#include "../Source/SynthEngine.h"
#include "../Source/Arpeggiator.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <cstdio>
#include <vector>

// 互いに関係のない検査をまとめて走らせる（CPU のコアに分けて、結果は順に出す）
struct Check
{
    std::string name;
    std::function<bool (std::string& detail)> run;
};

static bool runChecks (const char* group, const std::vector<Check>& checks)
{
    std::vector<char> passed (checks.size(), 0);
    std::vector<std::string> details (checks.size());
    std::atomic<size_t> next { 0 };
    std::vector<std::thread> threads;
    const auto cores = std::max (1u, std::thread::hardware_concurrency());
    for (unsigned t = 0; t < std::min ({ cores, 12u, (unsigned) checks.size() }); ++t)
        threads.emplace_back ([&]
        {
            for (size_t i; (i = next++) < checks.size();)
                passed[i] = checks[i].run (details[i]) ? 1 : 0;
        });
    for (auto& t : threads) t.join();
    bool ok = true;
    for (size_t i = 0; i < checks.size(); ++i)
    {
        std::printf ("%s: %-46s %-32s %s\n", group, checks[i].name.c_str(), details[i].c_str(), passed[i] ? "ok" : "FAIL");
        ok &= passed[i] != 0;
    }
    return ok;
}

template <typename... Args>
static std::string text (const char* format, Args... args)
{
    char s[200];
    std::snprintf (s, sizeof (s), format, args...);
    return s;
}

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
    0,0, 0,1,.5f, 1,220,
    0, 0,0,.5f,0,0,0,0, 0,0,0,0, 0 };  // 最後の行は LFO の Sync・LFO 2・アフタータッチ・Stack。その上は  // EQ・フェイザー（初期値はオフ）、ドライブの Type・Tone、コーラスの Rate・Depth・Mix  // ディレイ・リバーブの追加分とエフェクトのオン / オフ

struct Set { int id; float value; };  // つまみ 1 つの設定

struct Case { const char* name; std::initializer_list<Set> v; };

// つまみ・スイッチを鳴らしながら変えても段差（プチッ）が出ないか。暗い持続音（いちばん目立つ）で、変えてからの 0.45 秒の
// 2 階差分の山を、変える前・落ち着いた後の山と比べる（+6 dB を超えたら失敗）。そのあと値がきちんと設定に落ち着くか
static bool smoothTests()
{
    using namespace pid;
    using PV = std::initializer_list<Set>;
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
    std::vector<Check> checks;
    for (const auto& c : cases)
        checks.push_back ({ c.name, [&c, sr, B, t0, len] (std::string& detail)
    {
        std::vector<float> L ((size_t) len), R ((size_t) len);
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
        detail = text ("%+6.1f dB  %s", db, e.isSettled() ? "settled" : "STILL MOVING");
        return db < 6.0 && e.isSettled();
    } });
    return runChecks ("smooth", checks);
}

//==============================================================================
// ここから下は、使い方の組み合わせで起きる不具合の検査（長く使ったあと・鍵を押したままの切り替え・ペダル・サンプルレート）

namespace df8
{
struct EngineTestAccess  // 音源の中をのぞく（SynthEngine.h の friend）
{
    static int& reverbPosition (Engine& e) { return e.rv.w; }
    static int note (const Engine& e, int voice) { return e.v[(size_t) voice].n; }
    static float pitch (const Engine& e, int voice) { return e.v[(size_t) voice].i1; }
    static float pitchB (const Engine& e, int voice) { return e.v[(size_t) voice].i2; }
    static float cutoff (const Engine& e, int voice) { return e.v[(size_t) voice].g; }
    static float lfoPhase (const Engine& e, int which) { return which == 1 ? e.lfo1.ph : e.lfo2.ph; }
    static float lfoHold (const Engine& e) { return e.lfo1.sh; }
    static int playing (const Engine& e, int note)  // その鍵を押さえているボイス
    {
        for (int i = 0; i < Engine::N; ++i) if (e.voiceState (i) == 2 && e.v[(size_t) i].n == note) return i;
        return -1;
    }
};
}

using Settings = std::vector<Set>;

// 音源ひとつと、そこから出た音
struct Take
{
    std::unique_ptr<df8::Engine> e = std::make_unique<df8::Engine>();
    double sr;
    std::vector<float> L, R;

    Take (const Settings& settings, double rate = 48000.0) : sr (rate)
    {
        for (int i = 0; i < pid::NUM; ++i) e->p[i] = defs[i];
        for (auto [k, v] : settings) e->p[k] = v;
        e->prepare (sr);
    }
    void on (std::initializer_list<int> notes, float vel = 0.8f) { for (int n : notes) e->noteOn (n, vel); }
    void off (std::initializer_list<int> notes) { for (int n : notes) e->noteOff (n); }
    void run (double seconds)
    {
        const size_t from = L.size(), n = (size_t) (seconds * sr + 0.5);
        L.resize (from + n);
        R.resize (from + n);
        for (size_t i = 0; i < n; i += 256)
            e->render (L.data() + from + i, R.data() + from + i, (int) std::min<size_t> (256, n - i));
    }
    int held() const { int c = 0; for (int i = 0; i < df8::Engine::N; ++i) c += e->voiceState (i) == 2; return c; }
    size_t at (double seconds) const { return std::min (L.size(), (size_t) (seconds * sr + 0.5)); }
};

static double dB (double x) { return 20.0 * std::log10 (std::max (x, 1.0e-9)); }

static double rms (const std::vector<float>& x, size_t from, size_t to)
{
    double s = 0;
    for (size_t i = from; i < to; ++i) s += (double) x[i] * x[i];
    return std::sqrt (s / (double) std::max<size_t> (1, to - from));
}

// 1 つの周波数の強さ（ハン窓）
static double partial (const std::vector<float>& x, size_t from, size_t to, double hz, double sr)
{
    const double w = 2.0 * 3.14159265358979 * hz / sr, n = (double) (to - from);
    double re = 0, im = 0;
    for (size_t i = from; i < to; ++i)
    {
        const double h = 0.5 - 0.5 * std::cos (2.0 * 3.14159265358979 * (double) (i - from) / n);
        re += h * x[i] * std::cos (w * (double) i);
        im += h * x[i] * std::sin (w * (double) i);
    }
    return 4.0 * std::sqrt (re * re + im * im) / n;
}

// 2 つの録音の違い（片方の大きさに対して）
static double difference (const std::vector<float>& a, const std::vector<float>& b, size_t from = 0)
{
    double d = 0, s = 0;
    for (size_t i = from; i < std::min (a.size(), b.size()); ++i) { d += (a[i] - b[i]) * (double) (a[i] - b[i]); s += (double) a[i] * a[i]; }
    return 10.0 * std::log10 (std::max (d, 1.0e-20) / std::max (s, 1.0e-20));
}

// いちばん鋭い角（2 階差分の山）。段差があると跳ね上がる
static double corner (const std::vector<float>& x, size_t from, size_t to)
{
    double m = 0;
    for (size_t i = std::max<size_t> (from, 2); i < to; ++i) m = std::max (m, (double) std::abs (x[i] - 2 * x[i - 1] + x[i - 2]));
    return m;
}

static const double kC4 = 261.6255653;

static bool situationTests()
{
    using namespace pid;
    std::vector<Check> checks;
    auto add = [&] (std::string name, std::function<bool (std::string&)> f) { checks.push_back ({ std::move (name), std::move (f) }); };

    // 長く使ったあとのリバーブ: 100 分後の位置から鳴らしても、始めと同じ音か（位置を float で引き算すると、端数が消えて荒れる）
    for (int type = 0; type < 3; ++type)
        add (text ("reverb type %d after 100 minutes", type), [type] (std::string& detail)
        {
            Take a ({ { rvt, (float) type }, { rvm, 1 } }), b ({ { rvt, (float) type }, { rvm, 1 } });
            df8::EngineTestAccess::reverbPosition (*b.e) = 100 * 60 * 48000;
            for (auto* t : { &a, &b }) { t->on ({ 48, 55, 60, 64 }); t->run (1.0); t->off ({ 48, 55, 60, 64 }); t->run (1.0); }
            const double d = difference (a.L, b.L);
            detail = text ("differs by %.0f dB", d);
            return d < -100.0;
        });

    // Voice Mode を、鍵を押したまま変える（音色を選び替えたときも同じ）: いちばん新しい鍵の音が続き、離せば全部止まる
    for (int from = 0; from < 3; ++from)
        for (int to = 0; to < 3; ++to)
            if (from != to)
                add (text ("voice mode %d -> %d with keys down", from, to), [from, to] (std::string& detail)
                {
                    bool pass = true;
                    for (bool lowFirst : { true, false })
                    {
                        Take t ({ { vm, (float) from } });
                        t.on ({ 48, 55, 60 });
                        t.run (0.2);
                        t.e->p[vm] = (float) to;
                        t.run (0.1);
                        const int now = t.held();
                        pass &= now == (to == 1 ? 8 : 1) && df8::EngineTestAccess::note (*t.e, 0) == 60;
                        if (lowFirst) t.off ({ 48, 55, 60 });
                        else t.off ({ 60, 55, 48 });
                        t.run (0.1);
                        pass &= t.held() == 0;
                        detail = text ("%d voices, %d after the keys are up", now, t.held());
                        if (! pass) break;
                    }
                    return pass;
                });

    // Poly は 8 つのボイスを順番に使う（いつも 1 番目が鳴ると、単音が片側に寄り、ボイスごとの個体差も聞こえない）
    add ("poly: single notes take the voices in turn", [] (std::string& detail)
    {
        Take t ({ { ar, .005f } });
        bool pass = true;
        for (int k = 0; k < 20; ++k)
        {
            const int n = 60 + k % 5;
            t.on ({ n });
            const int used = df8::EngineTestAccess::playing (*t.e, n);
            detail += text ("%d", used + 1);
            pass &= used == k % 8;
            t.run (0.02); t.off ({ n }); t.run (0.1);
        }
        return pass;
    });
    // 押さえている鍵のボイスは飛ばす。まだ鳴っている鍵を弾き直すと同じボイスで鳴り、順番は進まない
    add ("poly: held voices are skipped, a key played again keeps its voice", [] (std::string& detail)
    {
        Take t ({ { ar, 2 } });
        auto play = [&t, &detail] (int n) { t.on ({ n }); const int used = df8::EngineTestAccess::playing (*t.e, n) + 1; t.run (0.02); detail += text ("%d", used); return used; };
        bool pass = play (48) == 1 && play (50) == 2;
        t.off ({ 50 }); t.run (0.02);
        pass &= play (50) == 2;             // 余韻が残っているうちに弾き直した
        pass &= play (52) == 3;
        t.off ({ 50, 52 }); t.run (6.0);    // 48 だけ残して、ほかは消えた
        for (int k = 0; k < 9; ++k)
        {
            pass &= play (60 + k) == (k < 5 ? 4 + k : k - 3);   // 4 5 6 7 8、1 を飛ばして 2 3 4 5
            t.off ({ 60 + k }); t.run (6.0);
        }
        return pass && t.held() == 1;
    });
    // 8 つとも鳴っているとき: 離した鍵の余韻を先に、なければいちばん古い音を止めて使う
    add ("poly: a ninth note takes a released voice, else the oldest", [] (std::string& detail)
    {
        Take t ({ { ar, 5 } });
        t.on ({ 40, 41, 42, 43, 44, 45, 46, 47 }); t.run (0.05);
        t.off ({ 45 }); t.run (0.05);
        t.on ({ 60 }); t.run (0.05);
        const int released = df8::EngineTestAccess::playing (*t.e, 60);
        t.on ({ 62 }); t.run (0.05);
        const int oldest = df8::EngineTestAccess::playing (*t.e, 62);
        detail = text ("voices %d and %d", released + 1, oldest + 1);
        return released == 5 && oldest == 0 && t.held() == 8;
    });
    // 左右の置き場所: 続けて弾いた音は左右を行き来し、8 音で釣り合う。4 つの音の和音は、どの順番から始まっても真ん中のまわりに広がる
    add ("poly: notes change sides, and balance", [] (std::string& detail)
    {
        const Settings s { { spr, 1 }, { vin, 0 }, { ar, .005f }, { o2l, 0 }, { fenv, 0 }, { as, 1 } };
        Take t (s);
        bool pass = true;
        double side = 0, sumL = 0, sumR = 0;
        for (int k = 0; k < 8; ++k)
        {
            const size_t a = t.L.size();
            t.on ({ 60 }); t.run (0.2); t.off ({ 60 }); t.run (0.1);
            const double l = rms (t.L, a, t.L.size()), r = rms (t.R, a, t.R.size()), now = dB (l / r);
            pass &= k == 0 || now * side < 0;
            side = now; sumL += l * l; sumR += r * r;
        }
        double worst = 0, narrow = 99, wide = -99;
        for (int first = 0; first < 8; ++first)
        {
            Take c ({ { spr, .6f }, { vin, 0 }, { ar, .005f } });
            for (int k = 0; k < first; ++k) { c.on ({ 60 }); c.run (0.02); c.off ({ 60 }); c.run (0.1); }
            const size_t a = c.L.size();
            c.on ({ 48, 55, 60, 64 }); c.run (0.6);
            double l = 0, r = 0, mid = 0, d = 0;
            for (size_t i = a; i < c.L.size(); ++i)
            {
                l += c.L[i] * c.L[i]; r += c.R[i] * c.R[i];
                mid += (c.L[i] + c.R[i]) * (c.L[i] + c.R[i]); d += (c.L[i] - c.R[i]) * (c.L[i] - c.R[i]);
            }
            worst = std::max (worst, std::abs (10.0 * std::log10 (l / r)));
            const double width = 10.0 * std::log10 (d / mid);
            narrow = std::min (narrow, width); wide = std::max (wide, width);
        }
        const double all = 10.0 * std::log10 (sumL / sumR);
        detail = text ("8 notes %+.2f dB; chords off by %.1f dB, ", all, worst) + text ("width %.1f to %.1f dB", narrow, wide);
        return pass && std::abs (all) < 0.3 && worst < 1.5 && wide - narrow < 6.0;
    });

    for (bool byPanic : { false, true })
        add (byPanic ? "pedal is up after panic" : "pedal is up after prepare", [byPanic] (std::string& detail)
        {
            Take t ({});
            t.e->setSustain (true);
            if (byPanic) t.e->panic(); else t.e->prepare (48000);
            t.on ({ 60 }); t.run (0.1); t.off ({ 60 }); t.run (0.1);
            detail = text ("%d voices held", t.held());
            return t.held() == 0;
        });

    // Mono・Unison: ペダルで残した鍵へは戻らない（まだ押している鍵へは戻る）
    for (int mode : { 1, 2 })
        add (text ("mode %d: pedal up keeps the last pitch", mode), [mode] (std::string& detail)
        {
            Take t ({ { vm, (float) mode }, { ar, 2 } });
            t.e->setSustain (true);
            t.on ({ 72 }); t.run (0.1); t.off ({ 72 });
            t.on ({ 60 }); t.run (0.1); t.off ({ 60 });
            t.e->setSustain (false); t.run (0.05);
            const int letGo = df8::EngineTestAccess::note (*t.e, 0);
            Take u ({ { vm, (float) mode } });
            u.e->setSustain (true);
            u.on ({ 72 }); u.on ({ 60 }); u.run (0.1); u.off ({ 60 });
            u.e->setSustain (false); u.run (0.05);
            detail = text ("note %d, with C5 still down %d", letGo, df8::EngineTestAccess::note (*u.e, 0));
            return letGo == 60 && t.held() == 0 && df8::EngineTestAccess::note (*u.e, 0) == 72 && u.held() == (mode == 1 ? 8 : 1);
        });

    // All Notes Off: ペダルで残した音も離す。ペダルを踏んだままなら、次の音は残る
    add ("all notes off", [] (std::string& detail)
    {
        Take t ({});
        t.on ({ 48, 55 }); t.e->setSustain (true); t.off ({ 55 }); t.run (0.1);
        t.e->allNotesOff(); t.run (0.1);
        const int after = t.held();
        t.on ({ 60 }); t.run (0.05); t.off ({ 60 }); t.run (0.05);
        detail = text ("%d held, then %d with the pedal", after, t.held());
        return after == 0 && t.held() == 1;
    });

    // Panic: エフェクトの余韻まで止まり、そのあとは普通に鳴る
    add ("panic stops the voices and the effect tails", [] (std::string& detail)
    {
        Take t ({ { dmx, 1 }, { dfb, .9f }, { rvm, 1 }, { rvd, 10 }, { rvt, 2 }, { ar, 5 } });
        t.on ({ 48, 55, 60 }); t.run (1.0);
        t.e->panic(); t.run (0.5);
        const double quiet = dB (rms (t.L, t.at (1.1), t.at (1.5)));
        t.on ({ 60 }); t.run (0.5);
        const double again = dB (rms (t.L, t.at (1.6), t.at (2.0)));
        detail = text ("%.0f dB, next note %.0f dB", quiet, again);
        return quiet < -90.0 && again > -40.0;
    });

    // Sync を入れても Sub が鳴る（聞こえる高さ = Osc B の 1 オクターブ下）
    add ("sub oscillator with sync", [] (std::string& detail)
    {
        double v[2];
        for (int s = 0; s < 2; ++s)
        {
            Take t ({ { o1l, 0 }, { o2l, 0 }, { sub, 1 }, { pid::sync, (float) s }, { o2f, 0 }, { fc, 20000 }, { vin, 0 }, { fenv, 0 }, { as, 1 } });
            t.on ({ 60 }); t.run (0.6);
            v[s] = dB (partial (t.L, t.at (0.1), t.at (0.6), kC4 / 2, 48000));
        }
        detail = text ("off %.1f dB, on %.1f dB", v[0], v[1]);
        return std::abs (v[1] - v[0]) < 1.0;
    });

    // Osc B を固定（Key Off）: どの鍵でも、ベンド・LFO・Unison Detune がかかっても、Freq の高さのまま。Key On に戻せば鍵を追う
    add ("osc B off the keyboard stays at its frequency", [] (std::string& detail)
    {
        double worst = 0;
        for (int mode = 0; mode < 3; ++mode)
            for (float hz : { .5f, 220.0f, 8000.0f })
            {
                Take t ({ { vm, (float) mode }, { o2k, 0 }, { o2hz, hz }, { vin, 0 }, { ud, 1 }, { lp, 1 }, { gl, .5f }, { o2s, 7 } });
                t.e->setBend (1);
                t.on ({ 40 }); t.run (0.1); t.on ({ 80 }); t.run (0.1);
                for (int i = 0; i < (mode == 1 ? 8 : mode == 0 ? 2 : 1); ++i)
                    worst = std::max (worst, std::abs (df8::EngineTestAccess::pitchB (*t.e, i) * 96000.0 / hz - 1.0));
            }
        Take k ({ { o2k, 0 }, { vin, 0 }, { o2f, 0 } });
        k.on ({ 72 }); k.run (0.05); k.e->p[o2k] = 1; k.run (0.05);
        const double back = df8::EngineTestAccess::pitchB (*k.e, 0) * 96000.0;
        detail = text ("off by %.4f%%, back on: %.1f Hz", worst * 100, back);
        return worst < 1.0e-4 && std::abs (back - 2 * kC4) < 0.1;
    });
    // リングモジュレーターの和と差: A = C4（三角波）、B = 100 Hz 固定なら、161.6 Hz と 361.6 Hz だけが出て、元の音程は消える
    add ("ring mod with a fixed osc B gives sum and difference", [] (std::string& detail)
    {
        Take t ({ { o1w, 2 }, { o1l, 0 }, { o2w, 2 }, { o2l, 0 }, { ring, 1 }, { o2k, 0 }, { o2hz, 100 }, { fc, 20000 }, { fr, 0 }, { fenv, 0 },
                  { fdr, 0 }, { drv, 0 }, { vin, 0 }, { as, 1 } });
        t.on ({ 60 }); t.run (1.2);
        auto at = [&] (double hz) { return dB (partial (t.L, t.at (0.2), t.at (1.2), hz, 48000)); };
        const double low = at (kC4 - 100), high = at (kC4 + 100), key = at (kC4);
        detail = text ("%.1f and %.1f dB", low, high) + text (", the key %.1f dB", key);
        return low > -40 && std::abs (low - high) < 2.0 && key < low - 30;
    });

    // A と B の両方をサイン波にすると、和と差の 2 つの音だけになる（三角波だと、ほかの倍音も混じる）
    add ("ring mod of two sines is two pure tones", [] (std::string& detail)
    {
        auto rest = [] (float wave)
        {
            Take t ({ { o1w, wave }, { o1l, 0 }, { o2w, wave }, { o2l, 0 }, { ring, .2f }, { o2k, 0 }, { o2hz, 100 }, { fc, 20000 }, { fr, 0 }, { fenv, 0 },
                      { fdr, 0 }, { drv, 0 }, { vin, 0 }, { as, 1 } });
            t.on ({ 60 }); t.run (1.2);
            const size_t a = t.at (0.2), b = t.at (1.2);
            const double all = std::pow (rms (t.L, a, b), 2.0);
            double two = 0;
            for (double hz : { kC4 - 100, kC4 + 100 }) two += std::pow (partial (t.L, a, b, hz, 48000), 2.0) / 2;
            return 10.0 * std::log10 (std::max (all - two, 1.0e-14) / all);
        };
        const double sine = rest (4), tri = rest (2);
        detail = text ("the rest: %.1f dB, triangles %.1f dB", sine, tri);
        return sine < -35.0 && sine < tri - 10.0;
    });

    // Bypass: カットオフ・レゾナンス・HPF が効かない。入れて戻すと元の音。切り替えでプチッと鳴らない
    add ("filter bypass: open, smooth, and back to the same sound", [] (std::string& detail)
    {
        double worst = 0, click = 0, level = 0;
        for (int model = 0; model < 4; ++model)
        {
            const Settings dark { { ft, (float) model }, { o1w, 4 }, { o2l, 0 }, { fc, 60 }, { fr, .5f }, { hpf, 2000 }, { fenv, 0 }, { fkey, 0 }, { vin, 0 },
                                  { pid::as, 1 }, { drv, 0 }, { fdr, .1f } };
            Take plain (dark), t (dark);
            for (auto* x : { &plain, &t }) { x->on ({ 60 }); x->run (0.5); }
            t.e->setFilterBypass (true);  t.run (0.5); plain.run (0.5);
            level = dB (rms (t.L, t.at (0.7), t.at (1.0)) / rms (plain.L, plain.at (0.7), plain.at (1.0)));
            if (level < 20.0) return false;
            t.e->setFilterBypass (false); t.run (0.5); plain.run (0.5);
            for (size_t i = t.at (1.1); i < t.L.size(); ++i) worst = std::max (worst, (double) std::abs (t.L[i] - plain.L[i]));
            // サイン波なので、切り替えの前後 20 ms の動きは、鳴り続けている間の動きを超えない
            auto step = [&] (double a, double b) { double m = 0; for (size_t i = t.at (a); i < t.at (b); ++i) m = std::max (m, (double) std::abs (t.L[i + 1] - t.L[i])); return m; };
            click = std::max (click, std::max (step (0.49, 0.55), step (0.99, 1.05)) / step (0.7, 0.9));
        }
        detail = text ("back within %.1e, step x%.2f", worst, click);
        return worst < 1.0e-6 && click < 1.2;
    });

    // LFO の拍同期: 曲の位置がなければ弾き始めから、テンポどおりの速さで。DAW の再生中は曲の拍にぴったり合う
    add ("lfo sync without a song position: starts at the key, right speed", [] (std::string& detail)
    {
        Take t ({ { lsy, 8 }, { l2s, 13 } });  // 1/4 と 4/1
        t.e->setTempo (150);
        t.run (0.333);
        t.e->restartLfos();
        t.on ({ 60 });
        t.run (0.5);  // 1.25 拍
        const double a = df8::EngineTestAccess::lfoPhase (*t.e, 1), b = df8::EngineTestAccess::lfoPhase (*t.e, 2);
        detail = text ("%.4f, %.4f", a, b);
        return std::abs (a - 0.25) < 0.002 && std::abs (b - 1.25 / 16) < 0.002;
    });
    add ("lfo sync follows the song position, S&H once a cycle", [] (std::string& detail)
    {
        Take t ({ { lsy, 5 }, { lw, 4 }, { l2s, 12 } });  // 1/8 と 2/1
        t.e->setTempo (97);
        const double perSample = 97.0 / 60.0 / 48000.0;
        double worst = 0, pos = -1.37;  // 曲の頭より前（予備の拍）から
        int changes = 0;
        float last = 0;
        std::vector<float> buf (512);
        for (int k = 0; k < 2000; ++k)
        {
            const int n = 1 + (k * 37) % 200;  // ばらばらな長さのブロック
            if (k == 1000) pos = 40.0;         // 曲の途中へ飛ぶ
            t.e->setBeat (pos);
            for (int i = 0; i < n; ++i)
            {
                t.e->render (buf.data(), buf.data() + 256, 1);
                const float h = df8::EngineTestAccess::lfoHold (*t.e);
                if (h != last) { ++changes; last = h; }
            }
            pos += n * perSample;
            if (k == 1000) continue;  // 1 サンプルだけのブロック: LFO は 8 サンプルごとなので、まだ飛んでいない
            for (int which : { 1, 2 })
            {
                const double beats = which == 1 ? 0.5 : 8.0, want = pos / beats - std::floor (pos / beats);
                double d = std::abs (df8::EngineTestAccess::lfoPhase (*t.e, which) - want);
                worst = std::max (worst, std::min (d, 1.0 - d));
            }
        }
        // 通った拍: -1.37 から、それぞれのブロックの長さの合計
        double beatsRun = 0; for (int k = 0; k < 2000; ++k) beatsRun += (1 + (k * 37) % 200) * perSample;
        const double cycles = beatsRun / 0.5;
        detail = text ("off by %.5f, %d values in ", worst, changes) + text ("%.1f cycles", cycles);
        return worst < 0.0006 && std::abs (changes - cycles) <= 3.0;
    });
    // 2 つの LFO は別々の速さで、別々の行き先に効く
    add ("lfo 2 moves the pitch at its own rate", [] (std::string& detail)
    {
        Take t ({ { l2w, 3 }, { l2r, 2 }, { l2p, .5f }, { vin, 0 }, { lr, 7 } });  // 矩形波で ±3 半音
        t.on ({ 69 });
        t.run (0.2); const double up = df8::EngineTestAccess::pitch (*t.e, 0) * 96000;
        t.run (0.25); const double down = df8::EngineTestAccess::pitch (*t.e, 0) * 96000;
        detail = text ("%.1f and %.1f Hz", up, down);
        return std::abs (up - 440 * std::exp2 (0.25)) < 0.1 && std::abs (down - 440 * std::exp2 (-0.25)) < 0.1;
    });
    // アフタータッチ: 鍵ごとの値はその鍵だけ、チャンネルの値は全部に。離したあとの余韻は最後の強さのまま
    add ("aftertouch per key, per channel, and in the tail", [] (std::string& detail)
    {
        using A = df8::EngineTestAccess;
        Take t ({ { tcf, .4f }, { fenv, 0 }, { fkey, 0 }, { vin, 0 }, { ar, 3 }, { fc, 500 } });
        t.on ({ 60, 64 }); t.run (0.1);
        const float rest = A::cutoff (*t.e, 0);
        t.e->setPolyPressure (64, 1); t.run (0.2);
        const double other = A::cutoff (*t.e, 0) / rest, own = A::cutoff (*t.e, 1) / rest;  // 2 オクターブ
        t.off ({ 64 }); t.e->setPolyPressure (64, 0); t.run (0.2);
        const double tail = A::cutoff (*t.e, 1) / rest;
        t.e->setPressure (.5f); t.run (0.2);
        const double channel = A::cutoff (*t.e, 0) / rest;
        t.e->setPressure (0); t.e->setModWheel (1); t.run (0.2);
        const double wheelOff = A::cutoff (*t.e, 0) / rest;
        t.e->p[tcs] = 2; t.run (0.2);
        const double wheelOn = A::cutoff (*t.e, 0) / rest;
        detail = text ("x%.2f x%.2f ", other, own) + text ("x%.2f x%.2f ", tail, channel) + text ("x%.2f x%.2f", wheelOff, wheelOn);
        auto is = [] (double x, double want) { return std::abs (x / want - 1) < 0.02; };
        return is (other, 1) && is (own, 4) && is (tail, 4) && is (channel, 2) && is (wheelOff, 1) && is (wheelOn, 4);
    });
    add ("aftertouch level: +12 dB at full, no click on a jump", [] (std::string& detail)
    {
        Take t ({ { tcl, 1 }, { tcf, .3f }, { fc, 250 }, { fr, 0 }, { fenv, 0 }, { as, 1 }, { vin, 0 }, { drv, 0 }, { o2f, 0 } });
        t.on ({ 48 }); t.run (2.0);
        t.e->setPressure (1); t.run (1.0);
        auto peak = [&] (double a, double b) { double m = 0; for (size_t i = t.at (a); i < t.at (b); ++i) m = std::max (m, (double) std::abs (t.L[i] - 2 * t.L[i - 1] + t.L[i - 2])); return m; };
        const double jump = dB (peak (2.0, 2.4) / peak (2.5, 3.0));
        Take u ({ { tcl, 1 }, { drv, 0 }, { vin, 0 }, { as, 1 } });
        u.on ({ 48 }); u.run (2.0); u.e->setPressure (1); u.run (2.0);
        const double up = dB (rms (u.L, u.at (3.0), u.at (4.0)) / rms (u.L, u.at (1.0), u.at (2.0)));
        detail = text ("%+.1f dB, jump %+.1f dB", up, jump);
        return std::abs (up - 12.04) < 0.7 && jump < 6.0;
    });
    // Stack: 1 音に 2〜4 ボイス。同時に鳴らせる数はその分減り、離せば全部止まり、大きさはだいたい同じ、左右は釣り合う
    for (int size = 2; size <= 4; ++size)
        add (text ("stack x%d: voices per note, stealing, release", size), [size] (std::string& detail)
        {
            Take t ({ { stk, (float) (size - 1) }, { ar, .005f } });
            const int groups = 8 / size;
            auto count = [&] (int n) { int c = 0; for (int i = 0; i < 8; ++i) c += t.e->voiceState (i) == 2 && df8::EngineTestAccess::note (*t.e, i) == n; return c; };
            bool pass = true;
            for (int k = 0; k < groups; ++k) t.on ({ 48 + k });
            for (int k = 0; k < groups; ++k) pass &= count (48 + k) == size;
            t.run (0.05);
            t.on ({ 70 });  // いちばん古い音を止めて使う
            pass &= count (48) == 0 && count (49) == size && count (70) == size;
            t.on ({ 49 });  // 弾き直し: 同じボイスで
            pass &= count (49) == size && t.held() == groups * size;
            t.run (0.05);
            t.e->p[stk] = 0;  // 押したまま切っても、離せば止まる
            t.run (0.05);
            for (int k = 0; k < groups; ++k) t.off ({ 48 + k });
            t.off ({ 70 }); t.run (0.1);
            pass &= t.held() == 0;
            for (int i = 0; i < 8; ++i) pass &= t.e->voiceState (i) == 0;
            // 大きさと左右（たくさんの音の平均で）
            auto level = [] (int s, double& lr)
            {
                Take u ({ { stk, (float) s }, { ar, .005f }, { drv, 0 }, { spr, .5f } });
                for (int k = 0; k < 24; ++k) { u.on ({ 48 + k % 12 }); u.run (0.25); u.off ({ 48 + k % 12 }); u.run (0.02); }
                const double l = rms (u.L, 0, u.L.size()), r = rms (u.R, 0, u.R.size());
                lr = dB (l / r);
                return dB (std::sqrt ((l * l + r * r) / 2));
            };
            double one, many;
            const double a = level (0, one), b = level (size - 1, many);
            detail = text ("%+.1f dB, left - right %+.1f dB", b - a, many);
            return pass && std::abs (b - a) < 1.5 && std::abs (many) < 1.0;
        });
    // 基準ピッチ: 鍵の音は全部動き、固定にした Osc B は動かない
    add ("tuning A4 = 442 Hz", [] (std::string& detail)
    {
        Take t ({ { vin, 0 }, { o2k, 0 }, { o2hz, 100 } });
        t.e->setTuning (442);
        t.on ({ 69 }); t.run (0.05);
        const double a = df8::EngineTestAccess::pitch (*t.e, 0) * 96000, b = df8::EngineTestAccess::pitchB (*t.e, 0) * 96000;
        detail = text ("%.3f Hz, fixed osc B %.3f Hz", a, b);
        return std::abs (a - 442) < 0.01 && std::abs (b - 100) < 0.01;
    });

    // Poly Mod の Osc B → PW A
    add ("poly mod: osc B moves the pulse width", [] (std::string& detail)
    {
        const Settings base { { o1w, 1 }, { o2l, 0 }, { pmPW, 1 }, { vin, 0 }, { as, 1 } };
        Take a (base), b (base);
        b.e->p[pmO2] = .5f;
        for (auto* t : { &a, &b }) { t->on ({ 60 }); t->run (0.5); }
        const double d = difference (a.L, b.L, 4800);
        detail = text ("differs by %.1f dB", d);
        return d > -20.0;
    });

    // ハードシンクの折り返し: 96 kHz（中の計算のレート）で折り返した高い倍音が、聞こえる所に落ちてこないか
    for (int w = 0; w < 5; ++w)
        add (text ("sync without aliasing, wave %d", w), [w] (std::string& detail)
        {
            Take t ({ { o1w, (float) w }, { o2l, 0 }, { o2f, 0 }, { pid::sync, 1 }, { pmF, 1 }, { pmFe, .304f }, { pid::fs, 1 }, { fc, 20000 }, { fr, 0 },
                      { fenv, 0 }, { fvel, 0 }, { fdr, 0 }, { drv, 0 }, { vin, 0 }, { as, 1 }, { spr, 0 }, { vol, .5f } });
            t.on ({ 72 }, 1.0f); t.run (0.7);
            const size_t a = t.at (0.5), b = t.at (0.7);
            double wrong = 0;
            for (int k = 1; k < 200; ++k)
                if (const double hz = 96000.0 - k * kC4 * 2; hz > 20.0 && hz < 16000.0)
                    wrong += std::pow (partial (t.L, a, b, hz, 48000), 2.0) / 2;
            const double d = 10.0 * std::log10 (std::max (wrong, 1.0e-14)) - dB (rms (t.L, a, b));
            detail = text ("%.1f dB of the sound", d);
            return d < -55.0;
        });

    // 同じ設定なら、何度 prepare しても同じ音（音色の個体差が毎回変わらない）
    add ("the same sound after every prepare", [] (std::string& detail)
    {
        const Settings s { { vin, 1 }, { noise, .3f }, { lw, 4 }, { lf, .3f }, { lr, 9 }, { cho, 3 }, { rvm, .4f }, { dmx, .4f } };
        Take a (s), b (s);
        b.on ({ 40, 50 }); b.e->setSustain (true); b.run (0.3);
        b.e->prepare (48000); b.L.clear(); b.R.clear();
        for (auto* t : { &a, &b }) { t->on ({ 48, 60 }); t->run (0.6); }
        const double d = difference (a.L, b.L);
        detail = text ("differs by %.0f dB", d);
        return d < -150.0;
    });

    // Unison Detune と Stereo Spread は、鳴っている音にも効く
    add ("detune and spread act on a held note", [] (std::string& detail)
    {
        Take t ({ { vm, 1 }, { ud, 0 }, { spr, 0 }, { vin, 0 } });
        t.on ({ 60 }); t.run (0.2);
        t.e->p[ud] = 1; t.run (0.1);
        const double cents = 1200.0 * std::log2 (df8::EngineTestAccess::pitch (*t.e, 7) / df8::EngineTestAccess::pitch (*t.e, 0));
        Take u ({ { spr, 0 }, { vin, 0 } });
        u.on ({ 60 }); u.run (0.2);
        const double before = dB (rms (u.L, u.at (0.1), u.at (0.2)) / rms (u.R, u.at (0.1), u.at (0.2)));
        u.e->p[spr] = 1; u.run (0.2);
        const double after = dB (rms (u.L, u.at (0.3), u.at (0.4)) / rms (u.R, u.at (0.3), u.at (0.4)));
        detail = text ("%.0f cents, balance %.1f -> %.1f dB", cents, before, after);
        return std::abs (cents - 70.0) < 1.0 && std::abs (before) < 0.1 && std::abs (after) > 1.0;
    });

    // ディレイの Sync: 遅いテンポで長い拍がラインに収まらないときも、繰り返しは拍の上（30 BPM の 1/1 = 8 秒 → 半分の 4 秒）
    add ("delay sync stays on the beat at 30 BPM", [] (std::string& detail)
    {
        Take t ({ { dsy, 14 }, { dmx, 1 }, { dfb, 0 }, { dmd, 2 }, { ad, .05f }, { as, 0 }, { ar, .02f }, { aa, .001f } });
        t.e->setTempo (30);
        t.e->prepare (48000);
        t.on ({ 60 }, 1.0f); t.run (0.05); t.off ({ 60 }); t.run (4.5);
        size_t i = t.at (0.5);
        while (i < t.L.size() && std::abs (t.L[i]) < 0.01f) ++i;
        detail = text ("first repeat after %.3f s", (double) i / 48000);
        return std::abs ((double) i / 48000 - 4.0) < 0.01;
    });
    // DAW がありえないテンポを伝えてきても、時間が決まる（120 BPM として扱う）
    add ("delay sync survives a nonsense tempo", [] (std::string& detail)
    {
        const float tiny = df8::Engine::delaySeconds (14, .3f, 1.0e-40f), zero = df8::Engine::delaySeconds (14, .3f, 0.0f);
        detail = text ("%.2f s, %.2f s", tiny, zero);
        return tiny == 2.0f && zero == 2.0f;
    });
    // 始めの 1 音から、設定したとおりの時間で繰り返す
    add ("delay time is right from the first note", [] (std::string& detail)
    {
        Take t ({ { pid::dt, .1f }, { dmx, 1 }, { dfb, 0 }, { dmd, 2 }, { ad, .02f }, { as, 0 }, { ar, .01f }, { aa, .001f } });
        t.on ({ 60 }, 1.0f); t.run (0.03); t.off ({ 60 }); t.run (0.6);
        size_t i = t.at (0.06);
        while (i < t.L.size() && std::abs (t.L[i]) < 0.01f) ++i;
        detail = text ("first repeat after %.3f s", (double) i / 48000);
        return std::abs ((double) i / 48000 - 0.1) < 0.005;
    });

    // どのサンプルレートでも同じ音（48 kHz に対する、倍音の帯域ごとの大きさ）
    struct RateCase { const char* name; Settings s; int note; };
    static const Settings open { { fc, 18000 }, { fr, 0 }, { fenv, 0 }, { vin, 0 }, { as, 1 }, { drv, 0 } };
    auto with = [] (Settings a, const Settings& b) { a.insert (a.end(), b.begin(), b.end()); return a; };
    const Settings blip { { as, 0 }, { ad, .05f } };
    for (const auto& c : { RateCase { "bass sine C1", with (open, { { o1l, 0 }, { o2l, 0 }, { o3l, 1 }, { o3w, 3 }, { o3o, 2 }, { o3f, 0 } }), 24 },
                           RateCase { "chorus", with (open, { { cho, 3 }, { chM, 1 } }), 60 },
                           RateCase { "ensemble", with (open, { { cho, 4 }, { chM, 1 } }), 60 },
                           RateCase { "spring", with (with (open, blip), { { rvm, 1 }, { rvt, 0 } }), 60 },
                           RateCase { "plate", with (with (open, blip), { { rvm, 1 }, { rvt, 1 } }), 60 },
                           RateCase { "hall", with (with (open, blip), { { rvm, 1 }, { rvt, 2 } }), 60 },
                           RateCase { "SEM resonance", { { ft, 2 }, { fr, .9f }, { fc, 1046.5f }, { fkey, 0 }, { fenv, 0 }, { vin, 0 }, { as, 1 }, { o2l, 0 } }, 48 } })
        for (double rate : { 96000.0, 192000.0 })
            add (text ("%s at %.0f kHz", c.name, rate / 1000), [c, rate] (std::string& detail)
            {
                double band[2][3] {};
                for (int k = 0; k < 2; ++k)
                {
                    Take t (c.s, k == 0 ? 48000.0 : rate);
                    t.on ({ c.note }, 1.0f); t.run (1.0);
                    const double f0 = kC4 * std::exp2 ((c.note - 60) / 12.0);
                    for (int h = 1; h * f0 < 14000 && h <= 54; ++h)
                    {
                        const double m = partial (t.L, t.at (0.25), t.at (1.0), h * f0, t.sr);
                        band[k][h * f0 < 1000 ? 0 : h * f0 < 5000 ? 1 : 2] += m * m;
                    }
                }
                double worst = 0;
                for (int b = 0; b < 3; ++b)
                    if (band[0][b] > 1.0e-9)
                    {
                        const double d = 10.0 * std::log10 (band[1][b] / band[0][b]);
                        if (std::abs (d) > std::abs (worst)) worst = d;
                    }
                detail = text ("%+.1f dB in the worst band", worst);
                return std::abs (worst) < 1.0;
            });
    for (double rate : { 96000.0, 192000.0 })
        add (text ("noise at %.0f kHz", rate / 1000), [rate] (std::string& detail)
        {
            double v[2];
            for (int k = 0; k < 2; ++k)
            {
                Take t ({ { o1l, 0 }, { o2l, 0 }, { noise, 1 }, { fc, 3000 }, { fr, 0 }, { fenv, 0 }, { vin, 0 }, { as, 1 } }, k == 0 ? 48000.0 : rate);
                t.on ({ 60 }, 1.0f); t.run (2.0);
                v[k] = dB (rms (t.L, t.at (0.1), t.at (2.0)));
            }
            detail = text ("%+.1f dB", v[1] - v[0]);
            return std::abs (v[1] - v[0]) < 0.7;
        });

    // 鳴らしながらの操作で、プチッと鳴らないか（変えたあとのいちばん鋭い角を、前後の落ち着いた音と比べる）
    struct Act { const char* name; Settings s; std::function<void (Take&)> start, act; };
    static const auto chord = [] (Take& t) { t.on ({ 48, 55, 60, 64 }); };
    static const Settings sine { { fc, 20000 }, { o1l, 0 }, { o2l, 0 }, { o3w, 3 }, { o3o, 2 }, { o3f, 0 }, { o3l, 1 } };
    for (const auto& c : { Act { "Mono, loud then soft, legato", { { vm, 2 }, { avel, 1 } }, [] (Take& t) { t.on ({ 48 }, 1.0f); }, [] (Take& t) { t.on ({ 50 }, .3f); } },
                           Act { "the same key again, louder", { { avel, 1 } }, [] (Take& t) { t.on ({ 48 }, .4f); }, [] (Take& t) { t.on ({ 48 }, 1.0f); } },
                           Act { "voice mode Unison -> Poly", { { vm, 1 } }, chord, [] (Take& t) { t.e->p[vm] = 0; } },
                           Act { "high-pass off and on again", with (sine, { { hpf, 300 } }), chord, [] (Take& t) { t.e->p[hpf] = 20; t.run (0.2); t.e->p[hpf] = 300; } },
                           Act { "reverb pre-delay 0 -> 60 ms", { { rvm, .8f }, { rvp, 0 } }, chord, [] (Take& t) { t.e->p[rvp] = .06f; } },
                           Act { "mod wheel, filter", { { lwh, 1 }, { lf, .3f } }, chord, [] (Take& t) { t.e->setModWheel (1); } },
                           Act { "mod wheel, tremolo", { { lwh, 1 }, { la, 1 } }, chord, [] (Take& t) { t.e->setModWheel (1); } },
                           Act { "stereo spread 0 -> 100%", { { spr, 0 } }, chord, [] (Take& t) { t.e->p[spr] = 1; } },
                           Act { "panic", { { dmx, .5f }, { rvm, .5f } }, chord, [] (Take& t) { t.e->panic(); } } })
        add (std::string ("no click: ") + c.name, [c] (std::string& detail)
        {
            double worst = -99;
            for (int k = 0; k < 4; ++k)  // 波のいろいろな位置で
            {
                Settings s { { fc, 250 }, { fr, 0 }, { fenv, 0 }, { aa, .05f }, { as, 1 }, { vin, 0 } };
                s.insert (s.end(), c.s.begin(), c.s.end());
                Take t (s);
                c.start (t);
                t.run (1.0 + k * 0.00127);
                const size_t from = t.L.size();
                c.act (t);
                t.run (1.5);
                double steady = 0, hit = 0;
                for (auto* x : { &t.L, &t.R })
                {
                    steady = std::max ({ steady, corner (*x, from - 24000, from), corner (*x, from + 48000, from + 72000) });
                    hit = std::max (hit, corner (*x, from, from + 24000));
                }
                worst = std::max (worst, dB (hit / std::max (steady, 1.0e-9)));
            }
            detail = text ("%+.1f dB", worst);
            return worst < 6.0;
        });

    // 四角い波のトレモロ: 切り替わる所が段差にならないか（トレモロなしの同じ音と比べる）
    add ("no click: square tremolo", [] (std::string& detail)
    {
        double v[2];
        for (int k = 0; k < 2; ++k)
        {
            Take t ({ { fc, 250 }, { fr, 0 }, { fenv, 0 }, { aa, .05f }, { as, 1 }, { vin, 0 }, { lw, 3 }, { lr, 2 }, { la, (float) k } });
            chord (t);
            t.run (3.0);
            v[k] = corner (t.L, t.at (1.0), t.at (3.0));
        }
        detail = text ("%+.1f dB", dB (v[1] / v[0]));
        return v[1] / v[0] < 2.0;
    });

    return runChecks ("use", checks);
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
        { "ring mod, osc B at 0.5 Hz", { {ring,1},{o2k,0},{o2hz,.5f},{o1l,.3f} } },
        { "fixed osc B 8 kHz, polymod + sync", { {ring,1},{o2k,0},{o2hz,8000},{sync,1},{pmO2,1},{pmF,1},{pmPW,1},{pmC,1},{sub,1} } },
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
        { "both LFOs on everything", { {lp,1},{lf,1},{lpw,1},{la,1},{lsy,1},{l2w,4},{l2s,3},{l2p,1},{l2f,1},{l2pw,1},{l2a,1} } },
        { "stack x4", { {stk,3},{ud,1},{spr,1} } },
        { "stack x3, polymod + sync", { {stk,2},{pmO2,1},{pmF,1},{pmC,1},{sync,1},{vin,1} } },
        { "touch at full (wheel)", { {tcs,2},{tcf,1},{tcv,1},{tcl,1},{fr,1},{drv,1} } },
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
    ok &= situationTests();
    return ok ? 0 : 1;
}
