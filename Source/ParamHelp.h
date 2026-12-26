#pragma once

#include "Lang.h"
#include "PluginProcessor.h"

// つまみにマウスを重ねたときの説明（日英）。1 行目は DAW に出る正式な名前
namespace ParamHelp
{
inline juce::String description (int index)
{
    using namespace pid;
    using Lang::tr;
    switch (index)
    {
        // オシレーター
        case o1w: case o2w: return tr ("波形。Saw は明るく厚い音、Pulse は中のうつろな音、Tri は柔らかい音、Saw+Pulse は両方を重ねた音、Sine は倍音のない音",
                                       "Waveform. Saw is bright and full, Pulse is hollow, Tri is soft, Saw+Pulse plays both together, Sine has no overtones");
        case o3w: return tr ("波形。Saw は明るく厚い音、Pulse は中のうつろな音、Tri は柔らかい音、Sine は倍音のない音",
                             "Waveform. Saw is bright and full, Pulse is hollow, Tri is soft, Sine has no overtones");
        case o1o: case o2o: case o3o: return tr ("音域。8' が普通の高さで、数が大きいほど低い", "Register. 8' is normal; larger numbers are lower");
        case o1pw: case o2pw: return tr ("パルス波の幅。50% で方形波、端に寄せるほど細い音。Pulse を含む波形のときに効く",
                                         "Width of the pulse wave. 50% is a square wave; towards either end the sound gets thinner. For waveforms with Pulse");
        case o1l: case o2l: case o3l: return tr ("このオシレーターの音量", "Volume of this oscillator");
        case sub: return tr ("Osc A の 1 オクターブ下の音を足す", "Adds a tone one octave below Osc A");
        case o2s: return tr ("音程を半音単位でずらす", "Shifts the pitch in semitones");
        case o2f: case o3f: return tr ("音程をわずかにずらす。ほかのオシレーターと少しずらすと厚い音になる",
                                       "Shifts the pitch slightly. A little apart from the other oscillators sounds thicker");
        case o2k: return tr ("On: 鍵盤の高さで鳴る。Off: どの鍵でも Freq の高さで鳴る（Ring や Poly Mod 向き）",
                             "On: follows the keyboard. Off: runs at Freq whatever you play (for Ring and Poly Mod)");
        case o2hz: return tr ("Key が Off のときの周波数", "Frequency while Key is Off");
        case sync: return tr ("Osc A を Osc B の周期に合わせて始め直す。Osc A の音程を変えると、音色が鋭く変わる",
                              "Osc A restarts with every cycle of Osc B. Changing the pitch of Osc A changes the tone sharply");
        case ring: return tr ("Osc A と Osc B を掛け合わせた音の量。鐘や金属のような響き", "Level of Osc A multiplied by Osc B, for bells and metallic tones");
        case noise: return tr ("ホワイトノイズの量", "Level of white noise");
        // フィルター
        case ft: return tr ("フィルターの種類。Ladder 24: 太く、急に削る。Ladder 12: ゆるやか。SEM: 柔らかい。SEM>Ladder: 2 つの直列",
                            "Type of filter. Ladder 24: full, cuts steeply. Ladder 12: gentler. SEM: soft. SEM>Ladder: both in series");
        case fsm: return tr ("SEM の出力。Morph: 下の Morph で連続して変える。Band: 中ほどだけを残す。SEM を含む種類のときに効く",
                             "Output of the SEM. Morph: set by the Morph knob. Band: keeps only the middle. For models with SEM");
        case fc: return tr ("この高さより上の音を削る。下げるほど暗い音", "Removes what is above this frequency. Lower is darker");
        case fr: return tr ("Cutoff のあたりを強調する。ラダーは最大の近くで自分から鳴り出す", "Emphasizes the sound around the cutoff. Near the maximum, the ladder oscillates by itself");
        case fdr: return tr ("フィルターへ強く送り込んで歪ませる", "Pushes more level into the filter, for distortion");
        case fenv: return tr ("FILTER ENV が Cutoff を動かす量。マイナスでは逆向き", "How far FILTER ENV moves the cutoff. Negative values move it the other way");
        case fkey: return tr ("高い鍵ほど Cutoff を上げる量", "How much higher keys raise the cutoff");
        case fvel: return tr ("強く弾くほど Env を深くする量", "How much harder playing deepens Env");
        case fmo: return tr ("SEM を LP（低い音を残す）→ Notch → HP（高い音を残す）へ連続して変える。SEM out が Morph のときに効く",
                             "Moves the SEM from low-pass (LP) through notch to high-pass (HP), with SEM out at Morph");
        case hpf: return tr ("低い音を削る、もう 1 つのフィルター", "A separate filter that removes low frequencies");
        // エンベロープ
        case fa: return tr ("フィルターが開ききるまでの時間", "Time for the filter to open");
        case fd: return tr ("開ききってから Sustain の高さに落ち着くまでの時間", "Time to fall from the peak to the Sustain level");
        case fs: return tr ("鍵を押している間に保つ、フィルターの開き", "How far the filter stays open while you hold the key");
        case frl: return tr ("鍵を離してからフィルターが閉じるまでの時間", "Time for the filter to close after you let go");
        case aa: return tr ("音が立ち上がるまでの時間", "Time for the sound to fade in");
        case ad: return tr ("立ち上がってから Sustain の音量に落ち着くまでの時間", "Time to fall from the peak to the Sustain level");
        case as: return tr ("鍵を押している間に保つ音量", "Volume while you hold the key");
        case ar: return tr ("鍵を離してから音が消えるまでの時間", "Time for the sound to fade out after you let go");
        case avel: return tr ("弾く強さで音量が変わる量", "How much your playing strength changes the volume");
        // Poly Mod
        case pmFe: return tr ("Poly Mod の元になる、FILTER ENV の量。マイナスでは逆向き", "Amount of FILTER ENV used as a Poly Mod source. Negative values invert it");
        case pmO2: return tr ("Poly Mod の元になる、Osc B の量。金属的な FM の音に", "Amount of Osc B used as a Poly Mod source, for metallic FM tones");
        case pmF: return tr ("Poly Mod で Osc A の音程を動かす", "Poly Mod moves the pitch of Osc A");
        case pmPW: return tr ("Poly Mod で Osc A のパルス幅を動かす", "Poly Mod moves the pulse width of Osc A");
        case pmC: return tr ("Poly Mod で Cutoff を動かす", "Poly Mod moves the cutoff");
        // LFO
        case lw: case l2w: return tr ("揺れの形。S&H は 1 周期ごとに高さが不規則に変わる", "Shape of the movement. S&H jumps to a new random value every cycle");
        case lwh: return tr ("Always: いつも揺れる。Mod Wheel: ホイールを上げた分だけ揺れる", "Always: always on. Mod Wheel: only as far as you raise the wheel");
        case lsy: case l2s: return tr ("揺れの速さをテンポに合わせる。1/1 は 4 拍、D は付点、T は 3 連符。Off では Rate の速さ",
                                       "Follows the tempo. 1/1 is four beats, D is dotted, T is a triplet. Off uses Rate");
        case lr: case l2r: return tr ("揺れの速さ。Sync が Off のときに効く", "Speed of the movement, while Sync is Off");
        case lp: case l2p: return tr ("音程を揺らす深さ（ビブラート）", "How far it moves the pitch (vibrato)");
        case lf: case l2f: return tr ("Cutoff を揺らす深さ", "How far it moves the cutoff");
        case lpw: case l2pw: return tr ("パルス幅を揺らす深さ", "How far it moves the pulse width");
        case la: case l2a: return tr ("音量を揺らす深さ（トレモロ）", "How far it moves the volume (tremolo)");
        case ldl: return tr ("鍵を押してから揺れが効き切るまでの時間", "Time from the start of a note until the movement is at full depth");
        // アフタータッチ
        case tcs: return tr ("何で効かせるか。Aftertouch（鍵を押し込む）、Mod Wheel、Both（両方）", "What controls it: Aftertouch (pressing into the keys), Mod Wheel, or Both");
        case tcf: return tr ("Cutoff を動かす量。マイナスでは暗くなる", "How far it moves the cutoff. Negative values make the sound darker");
        case tcv: return tr ("ビブラートを足す量。速さと形は LFO 1 のもの", "How much vibrato it adds, with the speed and shape of LFO 1");
        case tcl: return tr ("音量を上げる量（最大 +12 dB）", "How much louder it gets (up to +12 dB)");
        // ボイス
        case vm: return tr ("Poly: 和音。Unison: 8 ボイスを重ねた 1 音。Mono: 1 ボイスの 1 音", "Poly: chords. Unison: one note with all eight voices. Mono: one note, one voice");
        case stk: return tr ("Poly で 1 音に重ねるボイスの数。同時に弾ける音は、x2 で 4 音、x3・x4 で 2 音に減る",
                             "Voices per note in Poly. You can then play 4 notes at a time with x2, and 2 with x3 or x4");
        case ud: return tr ("Unison と Stack で重ねたボイスの、音程の開き", "How far apart in pitch the voices of Unison and Stack are");
        case gl: return tr ("前の音から滑らかに移る時間。Unison と Mono で効く", "Time to slide from one note to the next, in Unison and Mono");
        case vin: return tr ("ボイスごとの個体差と、ゆっくりした揺れの量", "Differences between the voices, and slow drift");
        case spr: return tr ("左右の広がり", "Stereo width");
        case pb: return tr ("ピッチベンドで動く幅", "Range of the pitch bend wheel");
        case vol: return tr ("この音色全体の音量", "Volume of the whole voice");
        // エフェクト
        case fxDrv: return tr ("ドライブ（歪み）を入れる・切る", "Switches the drive (distortion) on or off");
        case drt: return tr ("歪みの種類。Soft: 穏やか。Tube: 温かい。Fuzz: 激しい", "Type of distortion. Soft: gentle. Tube: warm. Fuzz: fierce");
        case drv: return tr ("歪みの量", "Amount of distortion");
        case drn: return tr ("歪みの音色。マイナスで暗く、プラスで明るく", "Tone of the distortion. Negative is darker, positive is brighter");
        case fxEq: return tr ("EQ を入れる・切る", "Switches the EQ on or off");
        case eqLo: return tr ("低い音（150 Hz あたりから下）の上げ下げ", "Boosts or cuts the lows (below about 150 Hz)");
        case eqMid: return tr ("Mid Freq のあたりの上げ下げ", "Boosts or cuts around Mid Freq");
        case eqMf: return tr ("Mid で上げ下げする高さ", "Frequency that Mid boosts or cuts");
        case eqHi: return tr ("高い音（6 kHz あたりから上）の上げ下げ", "Boosts or cuts the highs (above about 6 kHz)");
        case fxPha: return tr ("フェイザーを入れる・切る", "Switches the phaser on or off");
        case phSt: return tr ("段の数。多いほど濃いうねり", "Number of stages. More stages sound denser");
        case phS: return tr ("うねりの速さをテンポに合わせる。1/1 は 4 拍。Off では Rate の速さ", "Follows the tempo. 1/1 is four beats. Off uses Rate");
        case phR: return tr ("うねりの速さ。Sync が Off のときに効く", "Speed of the sweep, while Sync is Off");
        case phD: return tr ("うねりの深さ", "Depth of the sweep");
        case phF: return tr ("うねりの癖の強さ", "Strength of the phaser's color");
        case phM: return tr ("元の音に混ぜる量", "Amount mixed with the dry sound");
        case fxCho: return tr ("コーラスを入れる・切る", "Switches the chorus on or off");
        case cho: return tr ("コーラスの種類。I はゆるやか、II は速め、I+II は両方、Ensemble はストリングマシン風",
                             "Type of chorus. I is slow, II is faster, I+II is both, Ensemble is in the style of string machines");
        case chR: return tr ("揺れの速さ。種類ごとの速さの何倍か", "Speed, as a multiple of the normal speed of each mode");
        case chD: return tr ("揺れの深さ。100% が種類ごとの普通の深さ", "Depth. 100% is the normal depth of each mode");
        case chM: return tr ("元の音に混ぜる量", "Amount mixed with the dry sound");
        case fxDly: return tr ("ディレイを入れる・切る", "Switches the delay on or off");
        case dmd: return tr ("Ping-Pong: 左右に交互に返る。Stereo: 左右それぞれに返る。Mono: 真ん中に返る",
                             "Ping-Pong: goes from side to side. Stereo: left and right repeat separately. Mono: repeats in the center");
        case dsy: return tr ("間隔をテンポに合わせる。1/4 は 1 拍、D は付点、T は 3 連符。Off では Time の長さ",
                             "Follows the tempo. 1/4 is one beat, D is dotted, T is a triplet. Off uses Time");
        case dt: return tr ("返ってくるまでの時間。Sync が Off のときに効く", "Time between repeats, while Sync is Off");
        case dfb: return tr ("繰り返しの長さ", "How long it keeps repeating");
        case dhc: return tr ("繰り返しの高い音を削る。下げるほど、返るたびに暗くなる", "Removes highs from the repeats. Lower makes each repeat darker");
        case dlc: return tr ("繰り返しの低い音を削る", "Removes lows from the repeats");
        case dwo: return tr ("テープのような音程の揺れ", "Pitch wobble, like a tape");
        case dmx: return tr ("繰り返しを混ぜる量", "Amount of the repeats");
        case fxRev: return tr ("リバーブを入れる・切る", "Switches the reverb on or off");
        case rvt: return tr ("響きの種類。Spring: ばね。Plate: 鉄板。Hall: 広いホール", "Type of reverb: Spring, Plate, or a large Hall");
        case rvp: return tr ("響き始めるまでの間", "Gap before the reverb starts");
        case rvd: return tr ("響きの長さ", "Length of the reverb");
        case rvn: return tr ("響きの音色。マイナスで暗く、プラスで明るく", "Tone of the reverb. Negative is darker, positive is brighter");
        case rvl: return tr ("響きの低い音を削る", "Removes lows from the reverb");
        case rvm: return tr ("響きを混ぜる量", "Amount of reverb");
        // アルペジエーター
        case arpOn: return tr ("アルペジエーターを入れる・切る（音色と一緒に保存）", "Turns the arpeggiator on or off (saved with the voice)");
        case arpMode: return tr ("音の順番。Played は押した順、Chord は毎回押さえた音を全部鳴らす",
                                 "Order of the notes. Played is the order you pressed them; Chord plays all held notes on every step");
        case arpOct: return tr ("何オクターブ上まで登るか", "Number of octaves to go up through");
        case arpRate: return tr ("1 ステップの長さ（T は 3 連符）", "Length of one step (T is a triplet)");
        case arpLen: return tr ("何ステップで繰り返すか（ステップの番号のクリックでも決められる）", "Number of steps before the pattern repeats (or click a step number)");
        case arpSwing: return tr ("偶数番目のステップを遅らせて跳ねさせる", "Delays every second step (up to half a step)");
        case arpLatch: return tr ("鍵を離しても鳴らし続ける。次の和音を弾くと入れ替わる", "Keeps playing after the keys are released. A new chord replaces the old one");
        case arpBpm: return tr ("テンポ。DAW のテンポが分からないとき（Standalone など）に使う", "Tempo, when the host does not give one (Standalone)");
        default: return {};
    }
}

inline juce::String text (int index)
{
    return juce::String (paramDefs()[(size_t) index].name) + "\n" + description (index);
}
} // namespace ParamHelp
