#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "FactoryVoices.h"
#include "Lang.h"

using PD = ParamDef;

const std::array<ParamDef, pid::NUM>& paramDefs()
{
    static const juce::StringArray oct { "32'", "16'", "8'", "4'", "2'" }, offOn { "Off", "On" },
        lfoSync { "Off", "1/32", "1/16T", "1/16", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D", "1/2", "1/1", "2/1", "4/1", "8/1" },
        lfoWav { "Tri", "Sine", "Saw", "Square", "S&H" },
        wav { "Saw", "Pulse", "Tri", "Saw+Pulse", "Sine" };  // 音色ファイルは名前、エンジンは番号で見るので、足すときは最後に
    // Order must match pid::Id。拍ごとの値（pid::arpStep から）は下でまとめて作る
    static std::array<ParamDef, pid::NUM> defs { {
        { "o1w",  "Osc A Wave",      PD::Choice, 0, 4, 0, 1, "", wav },
        { "o1o",  "Osc A Octave",    PD::Choice, 0, 4, 2, 1, "", oct },
        { "o1pw", "Osc A PW",        PD::Lin, .05f, .95f, .5f, 0, "pct", {} },
        { "o1l",  "Osc A Level",     PD::Lin, 0, 1, .8f, 0, "pct", {} },
        { "sub",  "Sub Level",       PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "o2w",  "Osc B Wave",      PD::Choice, 0, 4, 0, 1, "", wav },
        { "o2o",  "Osc B Octave",    PD::Choice, 0, 4, 2, 1, "", oct },
        { "o2s",  "Osc B Semi",      PD::Lin, -12, 12, 0, 1, "st", {} },
        { "o2f",  "Osc B Fine",      PD::Lin, -50, 50, 7, 0, "ct", {} },
        { "o2pw", "Osc B PW",        PD::Lin, .05f, .95f, .5f, 0, "pct", {} },
        { "o2l",  "Osc B Level",     PD::Lin, 0, 1, .6f, 0, "pct", {} },
        { "sync", "Sync A to B",     PD::Choice, 0, 1, 0, 1, "", offOn },
        { "o3w",  "Osc C Wave",      PD::Choice, 0, 3, 0, 1, "", { "Saw", "Pulse", "Tri", "Sine" } },
        { "o3o",  "Osc C Octave",    PD::Choice, 0, 4, 1, 1, "", oct },
        { "o3f",  "Osc C Fine",      PD::Lin, -50, 50, -5, 0, "ct", {} },
        { "o3l",  "Osc C Level",     PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "ring", "Ring Mod",        PD::Lin, 0, 1, 0, 0, "pct", {} },  // Osc A × Osc B
        { "noise","Noise",           PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "ft",   "Filter Model",    PD::Choice, 0, 3, 0, 1, "", { "Ladder 24", "Ladder 12", "SEM", "SEM>Ladder" } },
        { "fsm",  "SEM Output",      PD::Choice, 0, 1, 0, 1, "", { "Morph", "Band" } },
        { "fc",   "Cutoff",          PD::Exp, 20, 20000, 1400, 0, "hz", {} },
        { "fr",   "Resonance",       PD::Lin, 0, 1, .2f, 0, "pct", {} },
        { "fdr",  "Filter Drive",    PD::Lin, 0, 1, .3f, 0, "pct", {} },
        { "fenv", "Filter Env Amt",  PD::Lin, -1, 1, .4f, 0, "bi", {} },
        { "fkey", "Key Track",       PD::Lin, 0, 1, .5f, 0, "pct", {} },
        { "fvel", "Filter Velocity", PD::Lin, 0, 1, .3f, 0, "pct", {} },
        { "fmo",  "SEM Morph",       PD::Lin, 0, 1, 0, 0, "mo", {} },
        { "hpf",  "HPF Cutoff",      PD::Exp, 20, 4000, 20, 0, "hpf", {} },  // 20 Hz = 切
        { "fa",   "Filter Attack",   PD::Exp, .001f, 10, .003f, 0, "s", {} },
        { "fd",   "Filter Decay",    PD::Exp, .005f, 10, .45f, 0, "s", {} },
        { "fs",   "Filter Sustain",  PD::Lin, 0, 1, .3f, 0, "pct", {} },
        { "frl",  "Filter Release",  PD::Exp, .005f, 10, .4f, 0, "s", {} },
        { "aa",   "Amp Attack",      PD::Exp, .001f, 10, .003f, 0, "s", {} },
        { "ad",   "Amp Decay",       PD::Exp, .005f, 10, .5f, 0, "s", {} },
        { "as",   "Amp Sustain",     PD::Lin, 0, 1, .8f, 0, "pct", {} },
        { "ar",   "Amp Release",     PD::Exp, .005f, 10, .35f, 0, "s", {} },
        { "avel", "Amp Velocity",    PD::Lin, 0, 1, .5f, 0, "pct", {} },
        { "pmFe", "PolyMod Filt Env",PD::Lin, -1, 1, 0, 0, "bi", {} },
        { "pmO2", "PolyMod Osc B",   PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "pmF",  "PolyMod > Freq A",PD::Choice, 0, 1, 0, 1, "", offOn },
        { "pmPW", "PolyMod > PW A",  PD::Choice, 0, 1, 0, 1, "", offOn },
        { "pmC",  "PolyMod > Filter",PD::Choice, 0, 1, 0, 1, "", offOn },
        { "lw",   "LFO Wave",        PD::Choice, 0, 4, 0, 1, "", lfoWav },
        { "lwh",  "LFO Depth By",    PD::Choice, 0, 1, 0, 1, "", { "Always", "Mod Wheel" } },
        { "lr",   "LFO Rate",        PD::Exp, .05f, 30, 5, 0, "hz", {} },
        { "lp",   "LFO > Pitch",     PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "lf",   "LFO > Filter",    PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "lpw",  "LFO > PW",        PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "ldl",  "LFO Delay",       PD::Sq, 0, 5, 0, 0, "s", {} },     // 押してから効き切るまで
        { "la",   "LFO > Amp",       PD::Lin, 0, 1, 0, 0, "pct", {} },  // トレモロ
        { "vm",   "Voice Mode",      PD::Choice, 0, 2, 0, 1, "", { "Poly", "Unison", "Mono" } },
        { "ud",   "Unison Detune",   PD::Lin, 0, 1, .3f, 0, "pct", {} },
        { "gl",   "Glide",           PD::Sq, 0, 1.5f, 0, 0, "s", {} },
        { "vin",  "Vintage",         PD::Lin, 0, 1, .35f, 0, "pct", {} },
        { "spr",  "Stereo Spread",   PD::Lin, 0, 1, .5f, 0, "pct", {} },
        { "pb",   "Bend Range",      PD::Lin, 1, 12, 2, 1, "st", {} },
        { "cho",  "Chorus",          PD::Choice, 0, 4, 0, 1, "", { "Off", "I", "II", "I+II", "Ensemble" } },  // Ensemble はあとから足した
        { "drv",  "Output Drive",    PD::Lin, 0, 1, .1f, 0, "pct", {} },
        { "dt",   "Delay Time",      PD::Exp, .02f, 1.5f, .35f, 0, "s", {} },
        { "dfb",  "Delay Feedback",  PD::Lin, 0, .95f, .35f, 0, "pct", {} },
        { "dmx",  "Delay Mix",       PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "rvt",  "Reverb Type",     PD::Choice, 0, 2, 1, 1, "", { "Spring", "Plate", "Hall" } },
        { "rvd",  "Reverb Decay",    PD::Exp, .3f, 10, 2, 0, "s", {} },
        { "rvm",  "Reverb Mix",      PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "vol",  "Volume",          PD::Lin, 0, 1, .7f, 0, "pct", {} },
        // ディレイとリバーブの追加（初期値は前からの固定の値。前の音色は同じ音で鳴る）
        { "dmd",  "Delay Mode",      PD::Choice, 0, 2, 0, 1, "", { "Ping-Pong", "Stereo", "Mono" } },
        { "dsy",  "Delay Sync",      PD::Choice, 0, 14, 0, 1, "", { "Off", "1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D",
                                                                    "1/4T", "1/4", "1/4D", "1/2T", "1/2", "1/2D", "1/1" } },
        { "dhc",  "Delay Hi Cut",    PD::Exp, 500, 16000, 3291, 0, "hz", {} },  // 3291 Hz = 前の固定の値（48 kHz のとき）
        { "dlc",  "Delay Lo Cut",    PD::Exp, 20, 2000, 20, 0, "hpf", {} },     // 20 Hz = 切
        { "dwo",  "Delay Wow",       PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "rvp",  "Reverb Pre-delay",PD::Sq, 0, .25f, 0, 0, "s", {} },          // 部屋ごとの間（Hall は 18 ms）に足す
        { "rvn",  "Reverb Tone",     PD::Lin, -1, 1, 0, 0, "bi", {} },          // 響きの高い音の減り方（±2 オクターブ）
        { "rvl",  "Reverb Lo Cut",   PD::Exp, 20, 1000, 20, 0, "hpf", {} },
        { "fxDrv","Drive On",        PD::Choice, 0, 1, 1, 1, "", offOn },
        { "fxCho","Chorus On",       PD::Choice, 0, 1, 1, 1, "", offOn },
        { "fxDly","Delay On",        PD::Choice, 0, 1, 1, 1, "", offOn },
        { "fxRev","Reverb On",       PD::Choice, 0, 1, 1, 1, "", offOn },
        // EQ とフェイザー（どちらも初期値はオフ）
        { "eqLo", "EQ Low",          PD::Lin, -12, 12, 0, 0, "db", {} },       // 150 Hz の棚
        { "eqMid","EQ Mid",          PD::Lin, -12, 12, 0, 0, "db", {} },       // 山 / 谷（Q 0.9）
        { "eqMf", "EQ Mid Freq",     PD::Exp, 200, 8000, 1000, 0, "hz", {} },
        { "eqHi", "EQ High",         PD::Lin, -12, 12, 0, 0, "db", {} },       // 6 kHz の棚
        { "phSt", "Phaser Stages",   PD::Choice, 0, 2, 0, 1, "", { "4 Stage", "6 Stage", "8 Stage" } },
        { "phS",  "Phaser Sync",     PD::Choice, 0, 8, 0, 1, "", { "Off", "1/16", "1/8", "1/4", "1/2", "1/1", "2/1", "4/1", "8/1" } },
        { "phR",  "Phaser Rate",     PD::Exp, .05f, 10, .5f, 0, "hz", {} },
        { "phD",  "Phaser Depth",    PD::Lin, 0, 1, .7f, 0, "pct", {} },
        { "phF",  "Phaser Feedback", PD::Lin, 0, .9f, .3f, 0, "pct", {} },
        { "phM",  "Phaser Mix",      PD::Lin, 0, 1, .5f, 0, "pct", {} },
        { "fxEq", "EQ On",           PD::Choice, 0, 1, 0, 1, "", offOn },
        { "fxPha","Phaser On",       PD::Choice, 0, 1, 0, 1, "", offOn },
        // ドライブとコーラスの追加（初期値では前と同じ音。どれも 0〜1 の真ん中などで、きっちり前の値になる範囲にしてある）
        { "drt",  "Drive Type",      PD::Choice, 0, 2, 0, 1, "", { "Soft", "Tube", "Fuzz" } },
        { "drn",  "Drive Tone",      PD::Lin, -1, 1, 0, 0, "bi", {} },          // 800 Hz を境に、暗く / 明るく（±6 dB）
        { "chR",  "Chorus Rate",     PD::Lin, -1, 1, 0, 0, "rate", {} },        // モードごとの速さに ×1/4〜×4
        { "chD",  "Chorus Depth",    PD::Lin, 0, 2, 1, 0, "pct", {} },          // モードごとの深さに 0〜200%
        { "chM",  "Chorus Mix",      PD::Lin, 0, 1, .5f, 0, "pct", {} },        // 50% = 前と同じ（元の音と揺れた音が半分ずつ）
        // Osc B の固定（Off で鍵を追わず、Freq の高さで鳴る。リングモジュレーター・Poly Mod・Sync 用）
        { "o2k",  "Osc B Key",       PD::Choice, 0, 1, 1, 1, "", offOn },
        { "o2hz", "Osc B Freq",      PD::Exp, .5f, 8000, 220, 0, "hz", {} },
        // LFO の拍同期と LFO 2（1/1 = 4 拍）。初期値では前と同じ音
        { "lsy",  "LFO Sync",        PD::Choice, 0, 14, 0, 1, "", lfoSync },
        { "l2w",  "LFO 2 Wave",      PD::Choice, 0, 4, 0, 1, "", lfoWav },
        { "l2s",  "LFO 2 Sync",      PD::Choice, 0, 14, 0, 1, "", lfoSync },
        { "l2r",  "LFO 2 Rate",      PD::Exp, .05f, 30, .5f, 0, "hz", {} },
        { "l2p",  "LFO 2 > Pitch",   PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "l2f",  "LFO 2 > Filter",  PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "l2pw", "LFO 2 > PW",      PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "l2a",  "LFO 2 > Amp",     PD::Lin, 0, 1, 0, 0, "pct", {} },
        // アフタータッチ（鍵ごと・チャンネル）。対応していない鍵盤では、モジュレーションホイールでも効かせられる
        { "tcs",  "Touch Source",    PD::Choice, 0, 2, 0, 1, "", { "Aftertouch", "Mod Wheel", "Both" } },
        { "tcf",  "Touch > Filter",  PD::Lin, -1, 1, 0, 0, "bi", {} },   // ±5 オクターブ
        { "tcv",  "Touch > Vibrato", PD::Lin, 0, 1, 0, 0, "pct", {} },   // LFO 1 の揺れを足す（最大で 2 半音）
        { "tcl",  "Touch > Level",   PD::Lin, 0, 1, 0, 0, "pct", {} },   // 最大で +12 dB
        { "stk",  "Poly Stack",      PD::Choice, 0, 3, 0, 1, "", { "Off", "x2", "x3", "x4" } },  // Poly で 1 音に重ねるボイス
        // アルペジエーター（あとから足した。古い .df8 では Off）
        { "arpOn",    "Arp On",       PD::Choice, 0, 1, 0, 1, "", offOn },
        { "arpMode",  "Arp Mode",     PD::Choice, 0, 5, 0, 1, "", { "Up", "Down", "Up/Down", "Played", "Random", "Chord" } },
        { "arpOct",   "Arp Octaves",  PD::Choice, 0, 3, 0, 1, "", { "1 Oct", "2 Oct", "3 Oct", "4 Oct" } },
        { "arpRate",  "Arp Rate",     PD::Choice, 0, 5, 3, 1, "", { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" } },
        { "arpLen",   "Arp Length",   PD::Lin, 1, 32, 16, 1, "len", {} },
        { "arpSwing", "Arp Swing",    PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "arpLatch", "Arp Latch",    PD::Choice, 0, 1, 0, 1, "", offOn },
        { "arpBpm",   "Tempo",        PD::Lin, 40, 240, 120, 1, "bpm", {} },  // DAW のテンポが分からないとき（Standalone）
    } };
    static const bool stepsMade = []
    {
        // 拍ごとの値。ID は arpV1〜arpV32 のように、拍の番号を 1 から
        static std::array<std::string, pid::kArpLanes * pid::kArpSteps> ids, names;
        static const char* laneId[] { "arpV", "arpG", "arpO", "arpS" };
        static const char* laneName[] { "Velocity", "Gate", "Octave", "" };
        for (int lane = 0; lane < pid::kArpLanes; ++lane)
            for (int k = 0; k < pid::kArpSteps; ++k)
            {
                const auto i = (size_t) (lane * pid::kArpSteps + k);
                ids[i] = laneId[lane] + std::to_string (k + 1);
                names[i] = "Arp Step " + std::to_string (k + 1) + (lane == pid::lanePlay ? "" : std::string (" ") + laneName[lane]);
                auto& d = defs[(size_t) pid::arpStepId (lane, k)];
                switch (lane)
                {
                    case pid::laneVel:  d = { nullptr, nullptr, PD::Lin, 0, 1, 1, 0, "pct", {} }; break;
                    case pid::laneGate: d = { nullptr, nullptr, PD::Lin, .05f, 1, .5f, 0, "gate", {} }; break;  // 1 = Tie
                    case pid::laneOct:  d = { nullptr, nullptr, PD::Lin, -2, 2, 0, 1, "oct", {} }; break;
                    default:            d = { nullptr, nullptr, PD::Choice, 0, 1, 1, 1, "", { "Rest", "Play" } }; break;
                }
                d.id = ids[i].c_str();
                d.name = names[i].c_str();
            }
        return true;
    }();
    juce::ignoreUnused (stepsMade);
    return defs;
}

static juce::String formatValue (const ParamDef& d, float v)
{
    const juce::String u (d.unit);
    if (u == "hpf" && v < 20.5f) return "off";
    if (u == "hz" || u == "hpf") return v < 999.5f ? (v < 9.995f ? juce::String (v, 2) : juce::String (juce::roundToInt (v))) + " Hz" : juce::String (v / 1000, 1) + " kHz";
    if (u == "s")  return v < 0.001f ? juce::String ("off") : v < 0.9995f ? juce::String (juce::roundToInt (v * 1000)) + " ms" : juce::String (v, 2) + " s";
    if (u == "bi") return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v * 100));
    if (u == "ct") return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " ct";
    if (u == "st") return (v > 0 && d.a < 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " st";
    if (u == "gate") return v >= df8::Arpeggiator::kTie ? juce::String ("Tie") : juce::String (juce::roundToInt (v * 100)) + "%";
    if (u == "oct") return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " oct";
    if (u == "len") return juce::String (juce::roundToInt (v)) + " steps";
    if (u == "rate") return juce::String::fromUTF8 ("\xc3\x97") + juce::String (std::exp2 (2.0f * v), 2);  // ×0.25〜×4.00
    if (u == "db") return (v > 0.05f ? "+" : "") + juce::String (std::abs (v) < 0.05f ? 0.0f : v, 1) + " dB";
    if (u == "bpm") return juce::String (juce::roundToInt (v)) + " BPM";
    if (u == "mo") return v < .17f ? "LP" : v < .42f ? "LP/N" : v < .58f ? "Notch" : v < .83f ? "N/HP" : "HP";
    return juce::String (juce::roundToInt (v * 100)) + "%";
}

// formatValue の逆: DAW で打ち込んだ文字を値に（"50%"、"20 ms"、"1.4 kHz"、"+3 dB"、"×2.00"、"Tie" など）。
// 単位を省いたときは表示と同じ単位として読む（s は範囲を超える数なら ms）
static float parseValue (const ParamDef& d, const juce::String& text)
{
    const juce::String u (d.unit);
    const auto t = text.trim().toLowerCase();
    if (t == "off" && (u == "hpf" || u == "s")) return d.a;
    if (u == "gate" && t == "tie") return d.b;
    if (u == "mo")
        for (auto [name, v] : { std::pair { "lp/n", .25f }, { "n/hp", .75f }, { "notch", .5f }, { "lp", 0.0f }, { "hp", 1.0f } })
            if (t == name) return v;
    // 数の前の記号（×・x）を飛ばして、数を読む
    const auto num = t.trimCharactersAtStart (juce::String::fromUTF8 ("\xc3\x97x "));
    float v = num.getFloatValue();
    const auto unitText = num.trimCharactersAtStart ("+-0123456789.,e ").trim();
    if (u == "hz" || u == "hpf") { if (unitText.startsWith ("k")) v *= 1000.0f; }
    else if (u == "s") { if (unitText.startsWith ("ms") || (unitText.isEmpty() && v > d.b)) v /= 1000.0f; }
    else if (u == "rate") v = std::log2 (juce::jmax (1.0e-6f, v)) * 0.5f;
    else if (u == "bi" || u == "gate" || u == "pct" || u.isEmpty()) v /= 100.0f;
    return juce::jlimit (d.a, d.b, v);
}

static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& d : paramDefs())
    {
        const juce::ParameterID id { d.id, 1 };
        if (d.kind == PD::Choice)
        {
            layout.add (std::make_unique<juce::AudioParameterChoice> (id, d.name, d.choices, (int) d.def));
            continue;
        }
        juce::NormalisableRange<float> r;
        if (d.kind == PD::Exp)
            r = juce::NormalisableRange<float> (d.a, d.b,
                [] (float s, float e, float n) { return s * std::pow (e / s, n); },
                [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); });
        else if (d.kind == PD::Sq)
            r = juce::NormalisableRange<float> (d.a, d.b,
                [] (float s, float e, float n) { return s + (e - s) * n * n; },
                [] (float s, float e, float v) { return std::sqrt (juce::jmax (0.0f, (v - s) / (e - s))); });
        else
            r = juce::NormalisableRange<float> (d.a, d.b, d.step);
        const ParamDef* dp = &d;
        layout.add (std::make_unique<juce::AudioParameterFloat> (id, d.name, r, d.def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction ([dp] (float v, int) { return formatValue (*dp, v); })
                                                 .withValueFromStringFunction ([dp] (const juce::String& t) { return parseValue (*dp, t); })));
    }
    return layout;
}

//==============================================================================
DF8Processor::DF8Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "DF8", makeLayout())
{
    const auto& defs = paramDefs();
    for (int i = 0; i < pid::NUM; ++i)
    {
        raw[(size_t) i] = apvts.getRawParameterValue (defs[(size_t) i].id);
        engine.p[i] = raw[(size_t) i]->load();
    }
    for (auto* p : getParameters())
        p->addListener (this);  // 画面の操作（ジェスチャー）を元に戻す履歴に

    // 画面の鍵盤への最初の知らせで、JUCE がメモリを確保する。音を作る側で起きないよう、ここで済ませておく
    struct : juce::MidiKeyboardState::Listener
    {
        void handleNoteOn (juce::MidiKeyboardState*, int, int, float) override {}
        void handleNoteOff (juce::MidiKeyboardState*, int, int, float) override {}
    } listener;
    keyboardState.addListener (&listener);
    keyboardState.processNextMidiEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 1));
    keyboardState.processNextMidiEvent (juce::MidiMessage::noteOff (1, 60));
    keyboardState.removeListener (&listener);

    loadFactoryPrograms();
    miniKeyboardShown = defaultMiniKeyboardShown();

    // 起動したときの音色（同梱の音色。なければ Init）
    int startup = 0;
    for (size_t i = 0; i < factoryPrograms.size(); ++i)
        if (factoryPrograms[i].fileName == kStartupVoice)
            startup = (int) i + 1;
    if (startup > 0)
        applyProgram (startup);
    else
        setCurrentVoice ({}, {}, false);
    clearHistory();
    startTimer (20);
}

DF8Processor::~DF8Processor()
{
    stopTimer();
    for (auto* p : getParameters())
        p->removeListener (this);
}

bool DF8Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void DF8Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    for (int i = 0; i < pid::NUM; ++i) engine.p[i] = raw[(size_t) i]->load();
    engine.prepare (sampleRate);
    arp.prepare (sampleRate);
    arpWasOn = false;
    arpStepShown = -1;
    scopeTap.sampleRate.store (sampleRate);
    temp.setSize (2, juce::jmax (1, samplesPerBlock));
    shortMidi.ensureSize (8192);
    keyboardState.reset();
    outGain = 1.0f;
    outGainStep = (float) (1.0 / (0.010 * sampleRate));
}

double DF8Processor::getTailLengthSeconds() const
{
    using namespace pid;
    auto v = [this] (int i) { return (double) raw[(size_t) i]->load(); };
    double t = 2.6 * v (ar);  // 音が -80 dB まで消える（個体差の分も）
    if (v (fxDly) > 0.5 && v (dmx) > 0.001)
    {
        const float host = arpHostBpm.load();
        const double time = df8::Engine::delaySeconds ((int) v (dsy), (float) v (pid::dt), host > 0.0f ? host : (float) v (arpBpm));
        t += time * (v (dfb) > 0.001 ? 1.0 + std::log (0.001) / std::log (v (dfb)) : 1.0);  // 繰り返しが -60 dB になるまで
    }
    if (v (fxRev) > 0.5 && v (rvm) > 0.0005)
        t += v (rvd) + v (rvp) + 0.1;
    return juce::jlimit (0.1, 60.0, t);
}

void DF8Processor::handleMidi (const juce::MidiMessage& m, bool arpOn)
{
    // 鍵とペダルはアルペジエーターにも知らせる（切っていても、押さえている鍵を覚えておく）
    if (m.isNoteOn())
    {
        if (! arp.isAnyDown()) engine.restartLfos();  // 弾き始め: 拍同期の LFO をここから（DAW の再生中は曲の拍のまま）
        arp.keyDown (m.getNoteNumber(), m.getFloatVelocity());
        if (! arpOn) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    }
    else if (m.isNoteOff())
    {
        arp.keyUp (m.getNoteNumber());
        if (! arpOn) engine.noteOff (m.getNoteNumber());
        engine.setPolyPressure (m.getNoteNumber(), 0.0f);
    }
    else if (m.isAftertouch()) engine.setPolyPressure (m.getNoteNumber(), (float) m.getAfterTouchValue() / 127.0f);
    else if (m.isChannelPressure()) engine.setPressure ((float) m.getChannelPressureValue() / 127.0f);
    else if (m.isPitchWheel()) engine.setBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isSustainPedalOn() || m.isSustainPedalOff())
    {
        // アルペジエーターを入れているときは、ペダルで離した鍵も並びに残す（音を伸ばすのではなく）
        arp.setPedal (m.isSustainPedalOn());
        if (! arpOn) engine.setSustain (m.isSustainPedalOn());
    }
    else if (m.isController() && m.getControllerNumber() == 1) engine.setModWheel ((float) m.getControllerValue() / 127.0f);
    else if (m.isAllNotesOff())
    {
        // 全部の鍵を離したのと同じ（余韻は残る）。踏んでいるペダルはそのまま
        const bool pedal = arp.isPedalDown();
        arp.reset();
        arp.setPedal (pedal);
        engine.allNotesOff();
    }
    else if (m.isAllSoundOff())
    {
        arp.reset();
        engine.panic();
    }
    else if (m.isResetAllControllers())
    {
        engine.setModWheel (0.0f);
        engine.setBend (0.0f);
        engine.setPressure (0.0f);
        for (int k = 0; k < 128; ++k) engine.setPolyPressure (k, 0.0f);
        arp.setPedal (false);
        engine.setSustain (false);
    }
}

void DF8Processor::readArpSettings()
{
    using namespace pid;
    auto& s = arpSettings;
    auto v = [this] (int i) { return raw[(size_t) i]->load(); };
    static constexpr double beats[] { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };  // 1/4 1/8 1/8T 1/16 1/16T 1/32
    s.mode = juce::roundToInt (v (arpMode));
    s.octaves = 1 + juce::roundToInt (v (arpOct));
    s.stepBeats = beats[juce::jlimit (0, 5, juce::roundToInt (v (arpRate)))];
    s.length = juce::roundToInt (v (arpLen));
    s.swing = v (arpSwing);
    s.latch = v (arpLatch) > 0.5f;
    s.bpm = v (arpBpm);
    for (int k = 0; k < kArpSteps; ++k)
    {
        auto& st = s.steps[k];
        st.vel = v (arpStepId (laneVel, k));
        st.gate = v (arpStepId (laneGate, k));
        st.oct = juce::roundToInt (v (arpStepId (laneOct, k)));
        st.play = v (arpStepId (lanePlay, k)) > 0.5f;
    }
}

void DF8Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    process (buffer, midi, false);
}

// DAW のバイパス: 10 ms で消して、止める。MIDI は受け続ける（そのあいだに離した鍵やペダルを取りこぼすと、戻したときに鳴り続ける）
void DF8Processor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    process (buffer, midi, true);
}

void DF8Processor::silenceAll()
{
    arp.releaseAll ([] (int, bool, int, float) {});
    engine.silence();
}

// 3 バイトより長いメッセージ（SysEx）を除く。DF-8 は使わないが、JUCE が読むたびにメモリを確保して複製してしまう
juce::MidiBuffer& DF8Processor::withoutLongMessages (juce::MidiBuffer& midi)
{
    if (std::none_of (midi.begin(), midi.end(), [] (const auto& meta) { return meta.numBytes > 3; }))
        return midi;
    shortMidi.clear();
    for (const auto meta : midi)
        if (meta.numBytes <= 3)
            shortMidi.addEvent (meta.data, meta.numBytes, meta.samplePosition);
    return shortMidi;
}

void DF8Processor::process (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& hostMidi, bool bypassed)
{
    juce::ScopedNoDenormals noDenormals;
    auto& midi = withoutLongMessages (hostMidi);
    const int total = buffer.getNumSamples(), largest = temp.getNumSamples();
    if (largest == 0)  // prepareToPlay の前
    {
        buffer.clear();
        return;
    }
    // ホストが処理を止めた（REAPER で FX のチェックを外したときなど）。止まっている間に離した鍵は知らされず、鳴り続けてしまうので、
    // 鍵とペダルを離したことにする。Latch の和音は残す（REAPER は再生を始めるときにも呼ぶので、並びが止まらないように）
    if (stopRequested.exchange (false))
    {
        silenceAll();
        keyboardState.reset();
        arp.releaseKeys();
        engine.setSustain (false);
        for (int k = 0; k < 128; ++k) engine.setPolyPressure (k, 0.0f);
    }
    keyboardState.processNextMidiBuffer (midi, 0, total, true);
    for (int i = 0; i < pid::NUM; ++i) engine.p[i] = raw[(size_t) i]->load();
    engine.setTuning (tuning.load (std::memory_order_relaxed));
    engine.setFilterBypass (filterBypass.load (std::memory_order_relaxed) && ! isNonRealtime());

    // 伝えられた大きさより大きいブロックは、区切って作る（ここで場所を取り直さないように）
    int start = 0;
    do
    {
        const int n = juce::jmin (largest, total - start);
        processPart (buffer, midi, start, n, bypassed);
        start += n;
    }
    while (start < total);
}

// buffer の start から n サンプル分の音を作る
void DF8Processor::processPart (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi, int start, int n, bool bypassed)
{
    const bool last = start + n >= buffer.getNumSamples();
    // この区切りの MIDI。ブロックの外を指すものは、いちばん近い端で
    auto forEachMessage = [&] (auto&& handle)
    {
        for (const auto meta : midi)
            if (const int at = juce::jmax (0, meta.samplePosition) - start; at >= 0 && (at < n || last))
                handle (meta.getMessage(), juce::jmin (at, n));
    };
    float* L = temp.getWritePointer (0);
    float* R = temp.getWritePointer (1);

    const bool arpOn = raw[pid::arpOn]->load() > 0.5f;
    engine.setPolyPressureForAll (arpOn);  // アルペジオの音は押した鍵そのものではないので、いちばん強いタッチを全部に
    if (bypassed && outGain <= 0.0f)
    {
        // バイパスで止まっている: 鍵・ペダル・ホイールだけ覚えておく
        if (panicWanted.exchange (false)) { arp.reset(); engine.silence(); }
        forEachMessage ([&] (const juce::MidiMessage& m, int) { handleMidi (m, arpOn); });
        buffer.clear (start, n);
        temp.clear();
        scopeTap.push (L, R, n);
        arpStepShown.store (-1, std::memory_order_relaxed);
        for (auto& s : voiceStates) s.store (0, std::memory_order_relaxed);
        return;
    }

    // アルペジエーター: テンポは DAW から（分からなければ Arp Tempo）。DAW が再生中なら拍の位置も合わせる
    readArpSettings();
    double hostPpq = std::numeric_limits<double>::quiet_NaN();
    float hostBpm = 0.0f;
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
        {
            if (const auto bpm = pos->getBpm(); bpm.hasValue() && *bpm > 0.0)
            {
                hostBpm = (float) *bpm;
                arpSettings.bpm = *bpm;
            }
            if (const auto ppq = pos->getPpqPosition(); ppq.hasValue() && pos->getIsPlaying() && hostBpm > 0.0f)
                hostPpq = *ppq + start / getSampleRate() * *pos->getBpm() / 60.0;
        }
    arpHostBpm.store (hostBpm, std::memory_order_relaxed);
    engine.setTempo ((float) arpSettings.bpm);  // ディレイの Sync も同じテンポ（DAW か Tempo のつまみ）
    if (std::isfinite (hostPpq)) engine.setBeat (hostPpq);  // DAW の再生中: 拍同期の LFO を曲の拍に合わせる
    else engine.clearBeat();

    int pos = 0;
    auto renderTo = [&] (int t)
    {
        if (t > pos) { engine.render (L + pos, R + pos, t - pos); pos = t; }
    };
    auto play = [&] (int t, bool on, int note, float vel)
    {
        renderTo (t);
        if (on) engine.noteOn (note, vel);
        else engine.noteOff (note);
    };
    auto atStart = [&] (int, bool on, int note, float vel) { play (0, on, note, vel); };

    if (panicWanted.exchange (false))
    {
        arp.reset();
        engine.panic();
    }
    if (arpOn != arpWasOn)
    {
        if (arpOn)
        {
            // 入れた: じかに鳴らしていた鍵を止めて、押さえている鍵からアルペジオを始める
            engine.setSustain (false);
            for (int k = 0; k < 128; ++k)
                if (arp.isDown (k)) engine.noteOff (k);
            arp.holdPhysicalOnly();
        }
        else
        {
            // 切った: アルペジオの音を止めて、押さえている鍵をじかに鳴らす
            arp.releaseAll (atStart);
            for (int k = 0; k < 128; ++k)
                if (arp.isDown (k)) engine.noteOn (k, arp.downVelocity (k));
            engine.setSustain (arp.isPedalDown());
        }
        arpWasOn = arpOn;
    }
    arp.beginBlock (arpSettings, hostPpq);

    int arpPos = 0;
    auto runArp = [&] (int t)
    {
        if (arpOn && t > arpPos)
        {
            const int base = arpPos;
            arp.advance (t - arpPos, [&] (int off, bool on, int note, float vel) { play (base + off, on, note, vel); });
        }
        arpPos = t;
    };
    forEachMessage ([&] (const juce::MidiMessage& m, int t)
    {
        runArp (t);
        renderTo (t);
        handleMidi (m, arpOn);
    });
    runArp (n);
    renderTo (n);
    arpStepShown.store (arpOn ? arp.getCurrentStep() : -1, std::memory_order_relaxed);

    if (const float target = bypassed ? 0.0f : 1.0f; outGain != target)
    {
        for (int i = 0; i < n; ++i)
        {
            outGain = target > outGain ? juce::jmin (target, outGain + outGainStep) : juce::jmax (target, outGain - outGainStep);
            const float g = outGain * outGain * (3.0f - 2.0f * outGain);
            L[i] *= g;
            R[i] *= g;
        }
        if (outGain <= 0.0f)
        {
            // 消えた: 音と余韻を空にして休む（戻したときに、古い余韻の続きが出ないように）
            silenceAll();
        }
    }

    if (buffer.getNumChannels() >= 2)
    {
        buffer.copyFrom (0, start, L, n);
        buffer.copyFrom (1, start, R, n);
        for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, start, n);
    }
    else if (buffer.getNumChannels() == 1)
    {
        buffer.copyFrom (0, start, L, n, 0.5f);
        buffer.addFrom (0, start, R, n, 0.5f);
    }

    scopeTap.push (L, R, n);
    touchShown.store (engine.touchLevel(), std::memory_order_relaxed);
    for (int i = 0; i < df8::Engine::N; ++i) voiceStates[i].store (engine.voiceState (i), std::memory_order_relaxed);
}

void DF8Processor::resetArpSteps()
{
    beginStep (false);
    const auto& defs = paramDefs();
    for (int i = pid::arpStep; i < pid::NUM; ++i)
        if (auto* p = apvts.getParameter (defs[(size_t) i].id))
            p->setValueNotifyingHost (p->getDefaultValue());
    endStep();
}

//==============================================================================
void DF8Processor::setParam (int index, float value)
{
    if (auto* p = apvts.getParameter (paramDefs()[(size_t) index].id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void DF8Processor::setTuning (float hz)
{
    hz = juce::jlimit (kMinTuning, kMaxTuning, hz);
    if (tuning.exchange (hz) != hz)
        updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));  // プロジェクトに保存する値が変わった
}

void DF8Processor::initVoice()
{
    filterBypass = false;
    beginStep (true);
    for (auto* p : getParameters())
        p->setValueNotifyingHost (p->getDefaultValue());
    setCurrentVoice ({}, {}, false);
    endStep();
}

void DF8Processor::randomise()
{
    filterBypass = false;
    beginStep (false);
    randomiseValues();
    endStep();
}

void DF8Processor::randomiseValues()
{
    juce::Random r;
    const auto& defs = paramDefs();
    auto f = [&] { return r.nextFloat(); };
    auto norm = [&] (int i, float n) { auto* p = apvts.getParameter (defs[(size_t) i].id); p->setValueNotifyingHost (n); };
    using namespace pid;
    for (int i : { o1w, o2w, o3w, ft, fsm, lw, cho }) norm (i, f());
    for (int i : { o1pw, o2pw, fr, fdr, fkey, fs, as, fmo, vin, spr }) setParam (i, defs[(size_t) i].a + (defs[(size_t) i].b - defs[(size_t) i].a) * f() * .9f);
    setParam (o1o, (float) (1 + r.nextInt (3)));
    setParam (o2o, (float) (1 + r.nextInt (3)));
    setParam (o2s, f() < .5f ? 0.0f : (float) std::array<int, 5> { -5, 3, 5, 7, 12 }[(size_t) r.nextInt (5)]);
    setParam (o2f, f() * 30 - 15);
    setParam (o2k, 1);  // 固定のままだと、どの鍵でも音程が合わない音色ばかりになる
    setParam (o1l, .5f + f() * .5f); setParam (o2l, f()); setParam (o3l, f() < .5f ? 0 : f() * .6f);
    setParam (sub, f() < .6f ? 0 : f() * .6f); setParam (noise, f() < .8f ? 0 : f() * .3f);
    setParam (ring, f() < .8f ? 0 : f() * .6f);
    norm (fc, .25f + f() * .55f); setParam (fenv, f() * 1.4f - .4f);
    norm (fa, f() * .6f); norm (fd, .2f + f() * .6f); norm (frl, .2f + f() * .6f);
    norm (aa, f() < .6f ? 0 : f() * .7f); norm (ad, .3f + f() * .5f); norm (ar, .2f + f() * .6f);
    setParam (pmFe, f() < .6f ? 0 : f() - .5f); setParam (pmO2, f() < .6f ? 0 : f() * .6f);
    setParam (pmF, f() < .4f ? 1.0f : 0.0f); setParam (pmPW, f() < .3f ? 1.0f : 0.0f); setParam (pmC, f() < .3f ? 1.0f : 0.0f);
    setParam (sync, f() < .25f ? 1.0f : 0.0f);
    norm (lr, f() * .7f); setParam (lf, f() < .5f ? 0 : f() * .4f); setParam (lpw, f() < .5f ? 0 : f() * .5f);
    norm (ldl, f() < .6f ? 0 : f() * .7f); setParam (la, f() < .85f ? 0 : f() * .5f);
    // 拍同期は切って、LFO 2 はときどきゆっくりしたうねりに。重ねると同時に鳴らせる音が減るので、重ねない
    setParam (lsy, 0); setParam (l2s, 0); setParam (stk, 0);
    norm (l2w, f()); norm (l2r, f() * .5f); setParam (l2p, 0); setParam (l2f, f() < .7f ? 0 : f() * .35f); setParam (l2pw, f() < .7f ? 0 : f() * .4f); setParam (l2a, 0);
    setParam (dmx, f() * .35f); norm (dt, .3f + f() * .6f); setParam (dfb, f() * .6f);
    norm (hpf, f() < .7f ? 0 : f() * .5f);
    norm (rvt, f()); norm (rvd, .2f + f() * .5f); setParam (rvm, f() < .4f ? 0 : f() * .35f);
}

//==============================================================================
// 今の音色・.df8 ファイル（AD-6 と同じ）
std::vector<float> DF8Processor::allParameterValues() const
{
    std::vector<float> v;
    for (auto* p : getParameters())
        v.push_back (p->getValue());
    return v;
}

void DF8Processor::setCurrentVoice (const VoiceFile::Info& info, const juce::File& file, bool modified)
{
    auto values = allParameterValues();
    {
        const juce::ScopedLock sl (voiceLock);
        voiceInfo = info;
        voiceFile = file;
        voiceSnapshot = std::move (values);
        voiceModifiedFlag = modified;
    }
    ++voiceVersion;
}

VoiceFile::Info DF8Processor::getVoiceInfo() const
{
    const juce::ScopedLock sl (voiceLock);
    return voiceInfo;
}

juce::File DF8Processor::getVoiceFile() const
{
    const juce::ScopedLock sl (voiceLock);
    return voiceFile;
}

bool DF8Processor::isVoiceModified() const
{
    const auto values = allParameterValues();
    const juce::ScopedLock sl (voiceLock);
    if (voiceModifiedFlag || values.size() != voiceSnapshot.size())
        return true;
    for (size_t i = 0; i < values.size(); ++i)
        if (std::abs (values[i] - voiceSnapshot[i]) > 1.0e-6f)
            return true;
    return false;
}

bool DF8Processor::saveVoice (const juce::File& file, const VoiceFile::Info& infoIn, juce::String& message)
{
    auto info = infoIn;
    const auto now = juce::Time::getCurrentTime().toISO8601 (true);
    if (info.created.isEmpty() || file != getVoiceFile())
        info.created = now;
    info.modified = now;

    if (! file.getParentDirectory().createDirectory()
        || ! file.replaceWithText (VoiceFile::toJson (*this, info, JucePlugin_VersionString), false, false, "\n"))
    {
        message = Lang::tr ("保存できませんでした: ", "Could not save: ") + file.getFullPathName();
        return false;
    }
    setCurrentVoice (info, file, false);
    message = Lang::tr ("保存しました: ", "Saved: ") + file.getFileName();
    return true;
}

void DF8Processor::relinkVoice (const juce::File& file, const VoiceFile::Info* info)
{
    {
        const juce::ScopedLock sl (voiceLock);
        voiceFile = file;
        if (info != nullptr)
        {
            voiceInfo.name = info->name;
            voiceInfo.category = info->category;
            voiceInfo.tags = info->tags;
        }
    }
    ++voiceVersion;
}

bool DF8Processor::loadVoice (const juce::File& file, juce::String& message)
{
    VoiceFile::Parsed parsed;
    juce::String error;
    if (! file.existsAsFile() || ! VoiceFile::parse (file.loadFileAsString(), *this, parsed, error))
    {
        message = file.getFileName() + ": " + (error.isEmpty() ? Lang::tr ("読み込めませんでした", "Could not read") : error);
        return false;
    }
    if (parsed.info.name.isEmpty())
        parsed.info.name = file.getFileNameWithoutExtension();
    applyParsedVoice (parsed, file);

    message = Lang::tr ("読み込みました: ", "Loaded: ") + file.getFileName();
    juce::StringArray notes;
    if (parsed.newerVersion)
        notes.add (Lang::tr ("新しい版の形式", "newer file format"));
    if (parsed.missing > 0)
        notes.add (juce::String (parsed.missing) + Lang::tr (" 個の無い値は初期値", " missing value(s) set to default"));
    if (parsed.invalid > 0)
        notes.add (juce::String (parsed.invalid) + Lang::tr (" 個の読めない値は初期値", " unreadable value(s) set to default"));
    if (parsed.unknown > 0)
        notes.add (juce::String (parsed.unknown) + Lang::tr (" 個の知らない値は無視", " unknown value(s) ignored"));
    if (! notes.isEmpty())
        message << " (" << notes.joinIntoString (", ") << ")";
    return true;
}

void DF8Processor::applyParsedVoice (VoiceFile::Parsed& parsed, const juce::File& file)
{
    filterBypass = false;
    beginStep (true);
    for (const auto& [p, v] : parsed.values)
        p->setValueNotifyingHost (v);
    setCurrentVoice (parsed.info, file, false);
    endStep();
}

//==============================================================================
// DAW のプログラム一覧（AD-6 と同じ）
void DF8Processor::loadFactoryPrograms()
{
    for (const auto& item : FactoryVoices::embedded())
    {
        const auto info = VoiceFile::infoFromVar (juce::JSON::parse (juce::String::fromUTF8 (item.data, item.size)));
        factoryPrograms.push_back ({ info.name.isNotEmpty() ? info.name : item.fileName.upToLastOccurrenceOf (".", false, false),
                                     info.category, item.fileName, item.data, item.size });
    }
    const auto& cats = VoiceFile::categories();
    const auto rank = [&cats] (const juce::String& c)
    {
        const int i = cats.indexOf (c);
        return i < 0 ? cats.size() : i;
    };
    std::stable_sort (factoryPrograms.begin(), factoryPrograms.end(), [&rank] (const FactoryProgram& a, const FactoryProgram& b)
    {
        if (rank (a.category) != rank (b.category))
            return rank (a.category) < rank (b.category);
        return a.name.compareNatural (b.name) < 0;
    });
}

const juce::String DF8Processor::getProgramName (int index)
{
    if (index == 0)
        return "Init";
    if (! juce::isPositiveAndBelow (index - 1, (int) factoryPrograms.size()))
        return {};
    const auto& fp = factoryPrograms[(size_t) (index - 1)];
    return fp.category.isNotEmpty() ? fp.category + ": " + fp.name : fp.name;
}

void DF8Processor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms()) || index == currentProgram.load())
        return;
    if (juce::MessageManager::existsAndIsCurrentThread())
        applyProgram (index);
    else
        pendingProgram = index;  // 音を出す処理などから呼ばれたときは、メッセージスレッドで読み込む（timerCallback）
}

void DF8Processor::timerCallback()
{
    const int index = pendingProgram.exchange (-1);
    if (juce::isPositiveAndBelow (index, getNumPrograms()) && index != currentProgram.load())
        applyProgram (index);
}

void DF8Processor::applyProgram (int index)
{
    if (index == 0)
    {
        currentProgram = 0;
        initVoice();
    }
    else
    {
        const auto& fp = factoryPrograms[(size_t) (index - 1)];
        VoiceFile::Parsed parsed;
        juce::String error;
        if (! VoiceFile::parse (juce::String::fromUTF8 (fp.data, fp.size), *this, parsed, error))
            return;
        currentProgram = index;
        if (parsed.info.name.isEmpty())
            parsed.info.name = fp.name;
        // Documents の Factory に同じファイルがあれば、そのファイルとつなぐ（Library から開いたときと同じ）
        const auto file = FactoryVoices::folder().getChildFile (fp.fileName);
        applyParsedVoice (parsed, file.existsAsFile() ? file : juce::File());
    }
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

// 番号は並び順なので、同梱の音色が増えるとずれる。どの音色だったかを、ファイル名で見つけ直す
int DF8Processor::programFromState (const juce::ValueTree& vt) const
{
    const int saved = vt.getProperty ("factoryProgram", 0);
    if (saved <= 0)
        return 0;
    if (vt.hasProperty ("factoryProgramFile"))
    {
        const auto file = vt.getProperty ("factoryProgramFile").toString();
        for (size_t i = 0; i < factoryPrograms.size(); ++i)
            if (factoryPrograms[i].fileName == file)
                return (int) i + 1;
    }
    else
    {
        // ファイル名の無い状態 = 1.0.0。1.0.0 の並びは、今の並びから、そのあとに足した音色を除いたもの。
        // 1.1.0 からはファイル名を保存するので、これから音色を足しても、ここには足さない
        static const juce::StringArray addedIn110 { "DF Deep Gong.df8", "DF Glass Pad.df8", "DF Pure Bell.df8", "DF Round Sub.df8", "DF Sine FM EP.df8" };
        int number = 0;
        for (size_t i = 0; i < factoryPrograms.size(); ++i)
            if (! addedIn110.contains (factoryPrograms[i].fileName) && ++number == saved)
                return (int) i + 1;
    }
    return juce::jlimit (0, (int) factoryPrograms.size(), saved);
}

//==============================================================================
void DF8Processor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (uiScale.load() > 0.0f)
        state.setProperty ("uiScale", uiScale.load(), nullptr);
    state.setProperty ("voiceInfo", juce::JSON::toString (VoiceFile::infoToVar (getVoiceInfo()), true), nullptr);
    state.setProperty ("voiceFile", getVoiceFile().getFullPathName(), nullptr);
    state.setProperty ("voiceModified", isVoiceModified(), nullptr);
    const int program = currentProgram.load();
    state.setProperty ("factoryProgram", program, nullptr);
    state.setProperty ("factoryProgramFile", program > 0 ? factoryPrograms[(size_t) (program - 1)].fileName : juce::String(), nullptr);
    state.setProperty ("miniKeyboard", miniKeyboardShown.load(), nullptr);
    state.setProperty ("pcKeyOctave", pcKeyOctave.load(), nullptr);
    state.setProperty ("miniScope", miniScopeShown.load(), nullptr);
    state.setProperty ("scope3D", scope3D.load(), nullptr);
    state.setProperty ("tuning", getTuning(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void DF8Processor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()) || xml->hasTagName ("AETHER"))  // AETHER は旧仮称 Aether-8 のときの保存
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            if (vt.getType() != apvts.state.getType())
            {
                juce::ValueTree renamed (apvts.state.getType());
                renamed.copyPropertiesAndChildrenFrom (vt, nullptr);
                vt = renamed;
            }
            if (vt.hasProperty ("uiScale"))
                uiScale = (float) vt.getProperty ("uiScale");
            miniKeyboardShown = (bool) vt.getProperty ("miniKeyboard", defaultMiniKeyboardShown());
            pcKeyOctave = juce::jlimit (pcKey::kMinOctave, pcKey::kMaxOctave, (int) vt.getProperty ("pcKeyOctave", pcKey::kDefaultOctave));
            miniScopeShown = (bool) vt.getProperty ("miniScope", true);
            scope3D = (bool) vt.getProperty ("scope3D", false);
            tuning = juce::jlimit (kMinTuning, kMaxTuning, (float) vt.getProperty ("tuning", 440.0f));
            // 番号だけ戻す（音は保存した値のまま）。後回しの切り替えは取り消す
            pendingProgram = -1;
            filterBypass = false;
            currentProgram = programFromState (vt);

            // 今の音色の情報。ライブラリーより前の状態には無いので、そのころのプリセットの名前にする
            VoiceFile::Info info;
            juce::File file;
            bool modified = false;
            if (vt.hasProperty ("voiceInfo"))
            {
                info = VoiceFile::infoFromVar (juce::JSON::parse (vt.getProperty ("voiceInfo").toString()));
                if (const auto path = vt.getProperty ("voiceFile").toString(); juce::File::isAbsolutePath (path))
                    file = juce::File (path);
                modified = (bool) vt.getProperty ("voiceModified", false);
            }
            if (! vt.hasProperty ("voiceInfo") && vt.hasProperty ("program"))
            {
                static const char* oldPresets[] { "DF SEM Brass", "DF Ladder Bass", "DF Poly Mod Bell", "DF Sync Lead",
                                                  "DF Analog Pad", "DF Unison Monster", "DF SEM Notch Funk", "Init" };
                const int old = (int) vt.getProperty ("program");
                info.name = juce::isPositiveAndBelow (old, (int) std::size (oldPresets)) ? oldPresets[old] : "Init";
            }

            for (auto key : { "program", "uiScale", "voiceInfo", "voiceFile", "voiceModified", "factoryProgram", "factoryProgramFile", "miniKeyboard", "pcKeyOctave", "miniScope", "scope3D", "tuning" })
                vt.removeProperty (key, nullptr);
            // 前の版の状態に無いパラメーター（あとから足したもの）は初期値に。
            // 書いておかないと replaceState は今の値をそのまま残す
            for (const auto& d : paramDefs())
                if (! vt.getChildWithProperty ("id", d.id).isValid())
                    if (auto* rp = apvts.getParameter (d.id))
                    {
                        juce::ValueTree child ("PARAM");
                        child.setProperty ("id", d.id, nullptr);
                        child.setProperty ("value", rp->convertFrom0to1 (rp->getDefaultValue()), nullptr);
                        vt.appendChild (child, nullptr);
                    }
            apvts.replaceState (vt);
            // 値を段階にきっちり合わせ直す。replaceState は「段階に丸めると同じ値」なら書き戻さないので、
            // 選択式に 0.885 のような値が入っていると、そのまま残ってしまう（AD-6 と同じ）
            for (auto* p : getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
                {
                    const float v = rp->getValue();
                    const float snapped = rp->convertTo0to1 (rp->convertFrom0to1 (v));
                    if (v != snapped)
                        rp->setValueNotifyingHost (snapped);
                }
            setCurrentVoice (info, file, modified);
        }
    clearHistory();  // 別のプロジェクト・状態の履歴は持ち越さない
}

//==============================================================================
// 元に戻す / やり直し（AD-6 と同じ）
DF8Processor::VoiceIdentity DF8Processor::currentIdentity() const
{
    const juce::ScopedLock sl (voiceLock);
    return { voiceInfo, voiceFile, voiceSnapshot, voiceModifiedFlag };
}

void DF8Processor::restoreIdentity (const VoiceIdentity& id)
{
    {
        const juce::ScopedLock sl (voiceLock);
        voiceInfo = id.info;
        voiceFile = id.file;
        voiceSnapshot = id.snapshot;
        voiceModifiedFlag = id.modifiedFlag;
    }
    ++voiceVersion;
}

void DF8Processor::beginStep (bool voiceChange)
{
    if (applyingHistory)
        return;
    if (stepDepth++ == 0)
    {
        stepStartValues = allParameterValues();
        stepStartIdentity = currentIdentity();
        stepVoiceChange = false;
    }
    stepVoiceChange = stepVoiceChange || voiceChange;
}

void DF8Processor::endStep()
{
    if (applyingHistory || stepDepth == 0 || --stepDepth > 0)
        return;
    HistoryStep step;
    const auto values = allParameterValues();
    for (size_t i = 0; i < values.size() && i < stepStartValues.size(); ++i)
        if (std::abs (values[i] - stepStartValues[i]) > 1.0e-6f)
            step.changes.push_back ({ (int) i, stepStartValues[i], values[i] });
    step.voiceChange = stepVoiceChange;
    if (step.voiceChange)
    {
        step.before = std::move (stepStartIdentity);
        step.after = currentIdentity();
    }
    else if (step.changes.empty())
    {
        return;  // 触っただけで値が変わらなかった
    }
    undoSteps.push_back (std::move (step));
    if (undoSteps.size() > kMaxHistory)
        undoSteps.erase (undoSteps.begin());
    redoSteps.clear();
    ++historyVersion;
}

void DF8Processor::parameterGestureChanged (int, bool gestureIsStarting)
{
    // 画面の操作だけを記録する（DAW のオートメーションなど、別のスレッドからのものは除く）
    if (! juce::MessageManager::existsAndIsCurrentThread())
        return;
    if (gestureIsStarting)
        beginStep (false);
    else
        endStep();
}

void DF8Processor::applyStep (const HistoryStep& step, bool backwards)
{
    const juce::ScopedValueSetter<bool> guard (applyingHistory, true);
    const auto& params = getParameters();
    for (const auto& c : step.changes)
        if (auto* p = params[c.index])
        {
            p->beginChangeGesture();  // DAW のオートメーションの記録にも残す
            p->setValueNotifyingHost (backwards ? c.before : c.after);
            p->endChangeGesture();
        }
    if (step.voiceChange)
        restoreIdentity (backwards ? step.before : step.after);
}

bool DF8Processor::undo()
{
    if (undoSteps.empty() || stepDepth > 0)
        return false;
    auto step = std::move (undoSteps.back());
    undoSteps.pop_back();
    applyStep (step, true);
    redoSteps.push_back (std::move (step));
    ++historyVersion;
    return true;
}

bool DF8Processor::redo()
{
    if (redoSteps.empty() || stepDepth > 0)
        return false;
    auto step = std::move (redoSteps.back());
    redoSteps.pop_back();
    applyStep (step, false);
    undoSteps.push_back (std::move (step));
    ++historyVersion;
    return true;
}

void DF8Processor::clearHistory()
{
    undoSteps.clear();
    redoSteps.clear();
    stepDepth = 0;
    ++historyVersion;
}

juce::AudioProcessorEditor* DF8Processor::createEditor() { return new DF8Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DF8Processor(); }
