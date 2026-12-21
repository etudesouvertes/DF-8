// Offline engine check: renders each filter model and voice mode, reports peak/RMS/NaN and CPU speed.
#include "../Source/SynthEngine.h"
#include <chrono>
#include <cstdio>

static const float defs[pid::NUM] = {
    0,2,.5f,.8f,0, 0,2,0,7,.5f,.6f,0, 0,1,-5,0,0,0,
    0,0,1400,.2f,.3f,.4f,.5f,.3f,0,20, .003f,.45f,.3f,.4f, .003f,.5f,.8f,.35f,.5f,
    0,0,0,0,0, 0,0,5,0,0,0,0,0, 0,.3f,0,.35f,.5f,2, 0,.1f,.35f,.35f,0, 1,2,0, .7f };

struct Case { const char* name; std::initializer_list<std::pair<int, float>> v; };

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
    return ok ? 0 : 1;
}
