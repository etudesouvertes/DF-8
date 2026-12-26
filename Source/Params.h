#pragma once

// Parameter indices shared by the DSP engine and the plugin wrapper.
namespace pid
{
inline constexpr int kArpSteps = 32;  // アルペジエーターの拍の数（最大）
enum ArpLane { laneVel, laneGate, laneOct, lanePlay, kArpLanes };  // 拍ごとの値の種類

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
    dmd, dsy, dhc, dlc, dwo,        // ディレイ: Mode・Sync・Hi Cut・Lo Cut・Wow（あとから足した）
    rvp, rvn, rvl,                  // リバーブ: Pre-delay・Tone・Lo Cut（あとから足した）
    fxDrv, fxCho, fxDly, fxRev,     // エフェクトの段ごとのオン / オフ（あとから足した。初期値はオン）
    eqLo, eqMid, eqMf, eqHi,        // EQ: Low・Mid・Mid の周波数・High（あとから足した）
    phSt, phS, phR, phD, phF, phM,  // フェイザー: Stages・Sync・Rate・Depth・Feedback・Mix（あとから足した）
    fxEq, fxPha,                    // EQ・フェイザーのオン / オフ（初期値はオフ）
    drt, drn,                       // ドライブ: Type・Tone（あとから足した）
    chR, chD, chM,                  // コーラス: Rate・Depth・Mix（あとから足した。初期値はモードごとの前の値のまま）
    o2k, o2hz,                      // Osc B: Key（鍵を追うか）・Freq（追わないときの周波数）（あとから足した。初期値は追う）
    lsy,                            // LFO: Sync（あとから足した。初期値はオフ）
    l2w, l2s, l2r, l2p, l2f, l2pw, l2a,  // LFO 2: Wave・Sync・Rate・行き先ごとの深さ（あとから足した。初期値は深さ 0）
    tcs, tcf, tcv, tcl,             // アフタータッチ: Source・Filter・Vibrato・Level（あとから足した。初期値は深さ 0）
    stk,                            // Poly で 1 音に重ねるボイスの数（あとから足した。初期値は重ねない）
    arpOn, arpMode, arpOct, arpRate, arpLen, arpSwing, arpLatch, arpBpm,
    arpStep,  // ここから拍ごとの値: Velocity ×32、Gate ×32、Octave ×32、Play ×32（arpStepId で番号を出す）
    NUM = arpStep + kArpLanes * kArpSteps
};

inline constexpr int arpStepId (int lane, int step) { return arpStep + lane * kArpSteps + step; }
}

// PC キーボードの Z で鳴る音のオクターブ（画面の鍵盤と、プロジェクトの保存で使う）
namespace pcKey
{
inline constexpr int kMinOctave = 2, kMaxOctave = 8, kDefaultOctave = 5;  // 5 → Z = C4（ノート 60）
}
