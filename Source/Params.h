#pragma once

// Parameter indices shared by the DSP engine and the plugin wrapper.
namespace pid
{
enum Id
{
    o1w, o1o, o1pw, o1l, sub,
    o2w, o2o, o2s, o2f, o2pw, o2l, sync,
    o3w, o3o, o3f, o3l, ring, noise,
    ft, fsm, fc, fr, fdr, fenv, fkey, fvel, fmo, hpf,
    fa, fd, fs, frl,
    aa, ad, as, ar, avel,
    pmFe, pmO2, pmF, pmPW, pmC,
    lw, lwh, lr, lp, lf, lpw, ldl, la,
    vm, ud, gl, vin, spr, pb,
    cho, drv, dt, dfb, dmx, rvt, rvd, rvm, vol,
    NUM
};
}
