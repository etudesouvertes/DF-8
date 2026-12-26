# DF-8 の紹介動画を作る: 台本を書き、DF8PromoRender で本物の音源と画面を書き出し、ffmpeg で MP4 にまとめる。
# 使い方: python tools/make_promo.py <出力フォルダー> [--ffmpeg <ffmpeg.exe>]
#   ffmpeg は --ffmpeg、環境変数 FFMPEG、imageio-ffmpeg、PATH の順に探す
import argparse, os, shutil, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BEAT = 60.0 / 112.0  # テンポ 112

# 系統ごとの音色めぐり: (音色, 字幕の大きい行, 小さい行, 弾き方, 音量 dB)
# 音量は書き出した音の大きさをそろえるため。大きく上げる音色は、余韻の短い音色のあとに置く（前の余韻まで上がらないように）
TOUR = [
    ("P5 Sync Sweep", "Prophet-5 style", "P5 Sync Sweep  -  synced lead, the filter envelope sweeps the pitch", "lead", 1.0),
    ("OB Brass", "Oberheim style", "OB Brass  -  fat SEM brass stabs", "stabs", -3.5),
    ("RL Chorus Pad", "Roland style", "RL Chorus Pad  -  Juno-style pad with chorus", "pad", -1.0),
    ("MG Lead", "Moog style", "MG Lead  -  ladder filter mono lead with glide", "lead2", 0.0),
    ("CS Strings", "Yamaha CS style", "CS Strings  -  CS-80 strings with ensemble and hall", "pad", 0.0),
    ("SC Pro-One Bass", "Sequential Circuits style", "SC Pro-One Bass  -  resonant, driven mono bass", "bass", 0.0),
    ("EM Space Warble", "EMS style", "EM Space Warble  -  ring modulation and sample & hold", "fx", 9.0),
    ("KG Sax", "Korg style", "KG Sax  -  MS-20 style high-pass and low-pass in series", "lead3", -1.5),
    ("EL Laser Harp", "Elka style", "EL Laser Harp  -  Synthex lead with echo and hall", "arp", 2.0),
    ("AR String Ensemble", "ARP style", "AR String Ensemble  -  Solina-style strings, 3-phase ensemble", "pad2", 1.5),
    ("CR Roadrunner EP", "Crumar style", "CR Roadrunner EP  -  electric piano with tremolo", "comp", 1.0),
    ("OS Screaming Lead", "OSCar style", "OS Screaming Lead  -  dual filter and overdrive", "lead", 0.0),
    ("CH Ring Bell", "Rhodes Chroma style", "CH Ring Bell  -  ring-modulated bell, velocity-sensitive", "arp2", 5.5),
    ("KA AX60 Pad", "Kawai / Akai style", "KA AX60 Pad  -  pulse-width sweep, chorus and hall", "pad", 0.0),
]
SEG = 4.4  # 1 音色の長さ（秒）。最後の 0.5 秒は余韻
SCOPE_SEG = 11.0  # Scope ページの場面の長さ（秒）
BAR2 = 8 * BEAT  # 音を作る場面の 1 段（2 小節、約 4.3 秒）
CARD = 2.6  # 場面の題の長さ（秒）
# アルペジエーターを入れた音色（音色, 大きい行, 小さい行, 押さえる和音, 音量 dB, 長さ）。テンポは音色のもの
NEW_TOUR = [
    ("DF Arp Gated Pad", "DF Arp Gated Pad", "Chord mode  -  rests and ties chop a held chord", [48, 55, 60, 63], 3.5, 5.2),
    ("DF Arp Crystal", "DF Arp Crystal", "Sixteenth triplets rising over three octaves", [60, 63, 67, 74], 0.0, 5.2),
    ("DF Arp Seq Bass", "DF Arp Seq Bass", "Accents and octave jumps from the step lanes", [36, 39, 43, 46], 4.0, 5.2),
]
# Sine を使った音色（音を作る場面「鐘」のあとに）。弾き方は phrase のもの
SINE_TOUR = [
    ("DF Sine FM EP", "DF Sine FM EP", "Osc B bends Osc A, like a two-operator FM piano", "comp", 0.0),
    ("DF Deep Gong", "DF Deep Gong", "A fixed 87 Hz sine: every key is a different gong", "gong", 9.0),
    ("DF Glass Pad", "DF Glass Pad", "Ring-modulated sines over a soft triangle", "pad", 0.0),
]
# サウンドロゴ（tools/promo の音色。8 声を 1 つの A4 に重ねる）と、オープニング・終わりの表題
LOGO_VOICE = "Sound Logo"
LOGO_GAIN = 3.0  # 本編より少し大きく（AD-6 と同じ）。新しく作った DF-8 で鳴らすので、冒頭と終わりは同じ音になる
LOGO_TITLE = "DF-8|8-Voice Analog Modelling Polysynth"

# C マイナーの和音（MIDI ノート）
Cm9 = [48, 55, 58, 62, 63]
Abmaj7 = [44, 51, 55, 60, 63]
Fm9 = [41, 48, 51, 55, 56]
Bb6 = [46, 53, 55, 58, 62]


def note(ev, t, n, dur, vel=0.8):
    ev.append((t, "on %.4f %d %.2f" % (t, n, vel)))
    ev.append((t + dur, "off %.4f %d" % (t + dur, n)))


def phrase(kind, t0, ev):
    b = BEAT

    def put(t, n, dur, vel=0.8):
        note(ev, t0 + t, n, dur, vel)

    def chord(t, ns, dur, vel=0.7):
        for i, n in enumerate(ns):
            put(t + i * 0.008, n, dur, vel)

    if kind in ("lead", "lead2", "lead3"):
        mel = {"lead": [(0, 1, 72), (1, .5, 75), (1.5, .5, 77), (2, 1.5, 79), (3.5, .5, 77), (4, .75, 75), (4.75, .25, 74), (5, 1.5, 72)],
               "lead2": [(0, .5, 67), (.5, .5, 70), (1, 1, 72), (2, .5, 75), (2.5, .5, 72), (3, 1, 70), (4, 2.5, 67)],
               "lead3": [(0, 1.5, 63), (1.5, .5, 65), (2, 1, 67), (3, .5, 70), (3.5, .5, 67), (4, 2.5, 65)]}[kind]
        for st, ln, n in mel:
            put(st * b, n, ln * b * 0.98 + 0.02, 0.85)  # 少し重ねてレガート
    elif kind == "stabs":
        for st, ln, c in [(0, .4, Cm9), (.75, .4, Cm9), (1.5, .4, Cm9), (2.5, 1.2, Abmaj7), (4, .4, Bb6), (4.75, .4, Bb6), (5.5, 1.0, Cm9)]:
            chord(st * b, [n + 12 for n in c[1:]], ln * b, 0.85)
    elif kind in ("pad", "pad2"):
        a, c2 = (Cm9, Abmaj7) if kind == "pad" else (Fm9, Cm9)
        chord(0, a, 3.2 * b, 0.6)
        chord(3.2 * b, c2, 3.4 * b, 0.6)
    elif kind == "bass":
        riff = [36, 36, 48, 36, 39, 36, 46, 48, 36, 36, 48, 36, 43, 41, 39, 34]
        for i, n in enumerate(riff[:13]):
            put(i * 0.5 * b, n, 0.42 * b, 0.95 if i % 4 == 0 else 0.75)
    elif kind == "fx":
        put(0, 60, 1.6, 0.8)
        put(1.9, 67, 1.6, 0.8)
    elif kind == "gong":
        put(0, 36, 3.6 * b, 0.9)
        put(4 * b, 43, 2.6 * b, 0.8)
    elif kind in ("arp", "arp2"):
        seq = [60, 63, 67, 72, 75, 72, 67, 63, 56, 60, 63, 68, 72, 68] if kind == "arp" else [72, 79, 75, 84, 77, 72, 79, 87]
        step = 0.5 if kind == "arp" else 0.75
        for i, n in enumerate(seq):
            put(i * step * b, n, step * b * 0.9, 0.6 + 0.3 * ((i * 7) % 5) / 4)
    elif kind == "comp":
        for st, ln, c in [(0, 1.4, Cm9), (1.5, .4, Cm9), (2, 1.4, Abmaj7), (3.5, .4, Abmaj7), (4, 2.5, Fm9)]:
            chord(st * b, [n + 12 for n in c], ln * b, 0.75)


# 音を作る場面。1 段 = 2 小節: (大きい行, 小さい行, 矢印の操作, 音量 dB)。
#   操作は (始まりからの秒, 終わり, ID, 値) = つまみを回す、終わりが None = 選ぶ、("click", 秒, 字) = 上の帯のボタン。
#   音量は、段の途中で変えるなら [(秒, dB), …]
def build(steps, t, ev, play):
    """段を順に並べる。play(t, 段の番号) が 2 小節分の音符を置く"""
    for i, (big, small, acts, db) in enumerate(steps):
        ev.append((t, "cap %.3f %s|%s" % (t, big, small)))
        for at, d in db if isinstance(db, list) else [(0, db)]:
            ev.append((t + at, "gain %.3f %.1f" % (t + at, d)))
        for a in acts:
            if a[0] == "click":
                ev.append((t + a[1], "click %.3f %s" % (t + a[1], a[2])))
            elif a[1] is None:
                ev.append((t + a[0], "pick %.3f %s %s" % (t + a[0], a[2], a[3])))
            else:
                ev.append((t + a[0], "turn %.3f %.3f %s %s" % (t + a[0], t + a[1], a[2], a[3])))
        play(t, i)
        t += BAR2
    return t


def card(ev, t, big, small):
    ev.append((t, "title %.3f %.3f %s|%s" % (t, t + CARD, big, small)))
    return t + CARD - 0.8  # 題が消えきる前に演奏を始める（無音を短く）


def raw_start(ev, t, **p):
    """Init から、フィルターも残響もない裸の音にする"""
    ev.append((t, "init %.3f" % t))
    base = dict(o2l="0%", fc="20.0 kHz", fr="0%", fdr="0%", fenv="0", fkey="0%", fvel="0%", aa="2 ms", ad="500 ms", ar="60 ms",
                drv="0%", vin="0%", spr="0%", vol="60%")
    base["as"] = "100%"
    base.update(p)
    for k, v in base.items():
        ev.append((t, "set %.3f %s %s" % (t, k, v)))


def bass_scene(t, ev):
    t = card(ev, t, "Build a bass", "From one raw saw wave to a fat analog bass")
    ev.append((t - 0.9, "page %.3f off" % (t - 0.9)))
    raw_start(ev, t - 0.9)
    riff = [36, 36, 48, 36, 39, 36, 46, 48, 36, 36, 48, 36, 43, 41, 39, 34]

    def play(t0, i):
        for k, n in enumerate(riff):
            legato = i >= 8 and k % 4 == 1  # グライドの段は、次の音へつなぐ
            note(ev, t0 + k * 0.5 * BEAT, n, (0.56 if legato else 0.42) * BEAT, 0.95 if k % 4 == 0 else 0.75)

    return build([
        ("1. One raw saw wave", "A single oscillator with the filter wide open", [], 11.0),
        ("2. Go low", "Osc A down to 16', plus a sub oscillator underneath", [(0.9, None, "o1o", "16'"), (2.1, 3.2, "sub", "50%")], 11.0),
        ("3. Add a second oscillator", "A few cents apart, the two waves beat against each other", [(0.7, None, "o2o", "16'"), (1.5, 2.4, "o2l", "70%"), (3.0, 3.9, "o2f", "+12 ct")], 11.0),
        ("4. Close the ladder filter", "24 dB per octave: the fizz goes, the weight stays", [(0.8, 3.0, "fc", "190 Hz")], 11.0),
        ("5. Let the envelope snap it open", "Every note gets a punchy attack", [(0.6, 1.6, "fenv", "+55"), (2.3, 3.1, "fs", "10%"), (3.4, 4.1, "fd", "220 ms")], 13.0),
        ("6. Resonance and filter drive", "Push the ladder: it growls and squelches", [(0.7, 1.8, "fr", "50%"), (2.5, 3.6, "fdr", "75%")], [(0, 13.0), (0.7, 11.0), (2.8, 8.0)]),
        ("7. Check it with Bypass", "Take the filter out for a moment, then bring it back", [("click", 0.55, "Bypass"), ("click", 2.65, "Bypass")], [(0, 8.0), (0.55, 4.5), (2.65, 8.0)]),
        ("8. Warm it up", "Output drive adds saturation", [(0.8, 2.2, "drv", "45%")], [(0, 8.0), (1.1, 4.0), (1.7, 1.5)]),
        ("9. Mono, glide and drift", "Legato notes slide; Vintage lets the pitch and cutoff wander", [(0.7, None, "vm", "Mono"), (1.4, 2.2, "gl", "70 ms"), (2.9, 3.8, "vin", "50%")], 1.5),
        ("Now play the filter", "One knob, a whole performance", [(0.3, 2.1, "fc", "900 Hz"), (2.3, 4.0, "fc", "160 Hz")], 1.0),
    ], t, ev, play)


def pad_scene(t, ev):
    t = card(ev, t, "Build a pad", "Drift, detune and slow movement: the analog charm")
    ev.append((t - 0.9, "page %.3f off" % (t - 0.9)))
    raw_start(ev, t - 0.9, o1w="Pulse", fc="5.0 kHz", ar="120 ms", lr="0.45 Hz", vol="50%")
    chords = [Cm9, Abmaj7, Fm9, Bb6]

    def play(t0, i):
        for n in chords[i % 4]:
            note(ev, t0 + 0.02, n + 12 if n < 46 else n, BAR2 - 0.06, 0.65)

    return build([
        ("1. A plain pulse wave", "Static and buzzy, like a cheap organ", [], 7.0),
        ("2. Make the pulse width breathe", "A slow LFO moves the width: classic PWM", [(0.8, 2.4, "lpw", "55%")], 7.0),
        ("3. Layer a detuned saw", "Two waves drifting in and out of phase", [(0.7, 1.7, "o2l", "65%"), (2.3, 3.3, "o2f", "-9 ct")], 7.0),
        ("4. Turn up Vintage", "Each of the 8 voices gets its own errors in pitch and cutoff, slowly wandering", [(0.7, 2.0, "vin", "75%"), (2.7, 3.7, "spr", "85%")], 7.0),
        ("5. Swap in the SEM filter", "A gentle 12 dB slope, closed down for warmth", [(0.8, None, "ft", "SEM"), (1.7, 3.4, "fc", "750 Hz")], 7.0),
        ("6. Slow everything down", "Soft attack, long release, and the filter opens with it",
         [(0.5, 1.1, "aa", "600 ms"), (1.6, 2.2, "ar", "2.20 s"), (2.7, 3.2, "fa", "1.40 s"), (3.6, 4.1, "fenv", "+30")], 8.0),
        ("7. Open the FX page", "Six effects in a row: click a box to switch one on", [("click", 0.8, "FX"), (2.2, None, "cho", "I+II")], 8.0),
        ("8. A slow phaser", "Adds one more layer of movement", [(0.7, None, "fxPha", "On"), (1.6, 2.4, "phR", "0.20 Hz"), (3.0, 3.8, "phM", "45%")], 8.0),
        ("9. Put it in a hall", "Echo and a long reverb for depth", [(0.5, 1.2, "dmx", "18%"), (1.8, None, "rvt", "Hall"), (2.4, 3.0, "rvd", "4.50 s"), (3.4, 4.1, "rvm", "35%")], 8.0),
        ("From a buzz to a living pad", "Nothing here stands still", [("click", 0.8, "FX")], 8.0),
        ("From a buzz to a living pad", "Nothing here stands still", [], 8.0),
    ], t, ev, play)


def bell_scene(t, ev):
    t = card(ev, t, "Build a bell", "Two sine waves and a ring modulator")
    ev.append((t - 0.9, "page %.3f off" % (t - 0.9)))
    raw_start(ev, t - 0.9, ar="300 ms", o2f="0 ct", o3o="8'", o3f="0 ct")

    def play(t0, i):
        for st, ln, n in [(0, 2, 60), (2, 2, 67), (4, 1, 63), (5, 1, 70), (6, 2, 72)]:
            note(ev, t0 + st * BEAT, n, ln * BEAT * 0.9, 0.8)

    return build([
        ("1. Take the overtones away", "New in 1.1: a sine wave for Osc A and B, one pure tone", [(2.1, None, "o1w", "Sine")], [(0, 8.0), (2.1, 11.5)]),
        ("2. Add a second sine", "Osc B sits an octave and ten semitones above",
         [(0.6, None, "o2w", "Sine"), (1.4, None, "o2o", "4'"), (2.1, 2.8, "o2s", "+10 st"), (3.3, 4.0, "o2l", "60%")], [(0, 11.5), (3.3, 9.5)]),
        ("3. Multiply the two", "Ring Mod keeps only their sum and difference: it turns to metal",
         [(0.6, 1.4, "ring", "95%"), (2.0, 2.7, "o1l", "0%"), (3.2, 3.9, "o2l", "0%")], 9.5),
        ("4. Strike it and let it ring", "No sustain, a long decay and a long release",
         [(0.6, 1.2, "as", "0%"), (1.8, 2.5, "ad", "3.20 s"), (3.1, 3.8, "ar", "2.60 s")], [(0, 9.5), (0.8, 13.0)]),
        ("5. Put a sine underneath", "Osc C plays the key itself, so the bell has a clear pitch", [(0.7, None, "o3w", "Sine"), (1.6, 2.6, "o3l", "60%")], 13.0),
        ("6. Hang it in a hall", "A long reverb carries the tail", [(0.6, None, "rvt", "Hall"), (1.4, 2.1, "rvd", "4.00 s"), (2.7, 3.5, "rvm", "30%")], 13.0),
        ("Three sine waves, one clear bell", "The factory voice DF Pure Bell is made this way", [], 13.0),
    ], t, ev, play)


def arp_scene(t, ev):
    t = card(ev, t, "Draw a pattern", "The 32-step arpeggiator")
    t1 = t - 0.9
    ev.append((t1, "voice %.3f P5 Pluck" % t1))
    ev.append((t1, "page %.3f arp" % t1))
    for k, v in (("arpBpm", "112 BPM"), ("dsy", "1/8D"), ("dmx", "18%")):
        ev.append((t1, "set %.3f %s %s" % (t1, k, v)))
    chords = [[48, 55, 58, 63], [44, 51, 55, 60], [41, 48, 56, 60], [46, 53, 58, 62]]

    def play(t0, i):
        for n in chords[i % 4]:
            note(ev, t0, n, BAR2 - 0.03, 0.8)

    end = build([
        ("Hold a chord, switch it on", "The Arp page: every held note takes its turn", [(1.6, None, "arpOn", "On")], [(0, -1.0), (1.5, 2.5)]),
        ("Order and range", "Six modes, up to four octaves", [(0.7, None, "arpMode", "Up/Down"), (2.2, None, "arpOct", "2 Oct")], 2.5),
        ("Draw the accents", "Drag across the velocity lane", [], 4.0),
        ("Rests and ties", "Switch steps off, let others run into the next", [], 4.0),
        ("Octave jumps", "Each step can leap up to two octaves", [], 4.0),
        ("One held chord, a whole riff", "The pattern is saved with the voice", [(0.6, 1.5, "arpSwing", "30%")], 4.0),
    ], t, ev, play)

    def step(a, b, lane, vals):
        ev.append((a, "step %.3f %.3f %s %s" % (a, b, lane, ",".join("%g" % v for v in vals))))

    step(t + 2 * BAR2 + 0.8, t + 2 * BAR2 + 2.8, "vel", [1, .3, .45, .8, .3, .45, 1, .3, .4, .8, .3, .45, 1, .35, .7, .5])
    step(t + 3 * BAR2 + 0.7, t + 3 * BAR2 + 1.9, "play", [1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 1, 0])
    step(t + 3 * BAR2 + 2.6, t + 3 * BAR2 + 3.8, "gate", [1, .4, .4, 1, .4, .4, .8, .4, .4, 1, .4, .4, .8, .4, .3, .3])
    step(t + 4 * BAR2 + 0.8, t + 4 * BAR2 + 2.2, "oct", [0, 0, 0, 1, 0, 0, -1, 0, 0, 1, 0, 0, 2, 0, 1, 0])
    return end


def script():
    ev = [(0, "size 1260 916")]
    # オープニング（AD-6・BZ-16 と同じ）: マークの青い点が出る 0.9 秒にサウンドロゴ（A4 を 1 音）
    # 溶けて見えてくる画面には、もう最初の音色を出しておく
    ev.append((0, "voice 0 " + TOUR[0][0]))
    ev.append((0, "logo 0 4.5 " + LOGO_TITLE))
    ev.append((0.9, "sting 0.9 %.1f 2.1 69 0.8 %s" % (LOGO_GAIN, LOGO_VOICE)))
    t = 4.5
    for voice, big, small, kind, db in TOUR:
        ev.append((t, "voice %.3f %s" % (t, voice)))
        ev.append((t, "gain %.3f %.1f" % (t, db)))
        ev.append((t, "cap %.3f %s|%s" % (t, big, small)))
        phrase(kind, t + 0.12, ev)
        t += SEG
    # Scope ページ: 2D で開き、3D に切り替えて、単音の変化を 3 秒分の積み重ねで見せる
    ev.append((t, "voice %.3f CH Sync Lead" % t))
    ev.append((t, "gain %.3f 0.0" % t))
    ev.append((t, "page %.3f 2d" % t))
    ev.append((t, "cap %.3f Scope page|Output waveform and spectrum" % t))
    ev.append((t + 2.6, "page %.3f 3d" % (t + 2.6)))
    ev.append((t + 2.6, "cap %.3f Scope page  -  3D view|The last 3 seconds stacked up, newest in front" % (t + 2.6)))
    for st, en, n in [(0.1, 2.4, 48), (2.7, 5.4, 48), (5.6, 8.2, 43), (8.4, 10.6, 46)]:
        ev.append((t + st, "on %.3f %d 0.8" % (t + st, n)))
        ev.append((t + en, "off %.3f %d" % (t + en, n)))
    t += SCOPE_SEG
    # 音を作る場面（ベース・パッド・鐘）、Sine の音色、アルペジエーター、アルペジエーターの音色
    t = bass_scene(t, ev)
    t = pad_scene(t, ev)
    t = bell_scene(t, ev)
    for voice, big, small, kind, db in SINE_TOUR:
        ev.append((t, "voice %.3f %s" % (t, voice)))
        ev.append((t, "gain %.3f %.1f" % (t, db)))
        ev.append((t, "cap %.3f %s|%s" % (t, big, small)))
        phrase(kind, t + 0.12, ev)
        t += SEG
    t = arp_scene(t, ev)
    for voice, big, small, held, db, seg in NEW_TOUR:
        ev.append((t, "voice %.3f %s" % (t, voice)))
        ev.append((t, "gain %.3f %.1f" % (t, db)))
        ev.append((t, "cap %.3f %s|%s" % (t, big, small)))
        for n in held:
            note(ev, t + 0.1, n, seg - 0.7, 0.8)
        t += seg
    ev.append((t, "page %.3f off" % t))
    # 機能の一覧（Synthex Pad の和音の上に）。終わりの表題の背景が入りきるまで残す
    ev.append((t, "voice %.3f EL Synthex Pad" % t))
    ev.append((t, "gain %.3f 2.5" % t))
    ev.append((t, "cap %.3f |" % t))
    for t0, t1, c in [(0.1, 3.2, Cm9), (3.3, 5.6, Abmaj7)]:
        for n in c:
            ev.append((t + t0, "on %.3f %d 0.6" % (t + t0, n)))
            ev.append((t + t1, "off %.3f %d" % (t + t1, n)))
    ev.append((t, "list %.3f %.3f What's inside|266 factory voices, 14 vintage styles and DF-8 originals|Saw, pulse, triangle and sine, with hard sync and ring modulator|Ladder and SEM filters, high-pass, poly mod"
                  "|Two LFOs with tempo sync, aftertouch, poly stack, analog drift|32-step arpeggiator: velocity, gate, octave and rest per step|Drive, EQ, phaser, chorus, delay, spring / plate / hall reverb"
                  "|Voice library: banks, categories, tags, search|Output scope with a 3D waterfall view|Free and open source  -  VST3 and Standalone for Windows" % (t + 0.2, t + 6.9)))
    # 終わりの表題（AD-6・BZ-16 と同じ）: Pad の余韻を下げ、青い点が出る 0.2 秒にサウンドロゴ
    ev.append((t + 6.0, "gain %.3f -40" % (t + 6.0)))
    ev.append((t + 6.4, "ending %.3f %.3f %s" % (t + 6.4, t + 10.9, LOGO_TITLE)))
    ev.append((t + 6.6, "sting %.3f %.1f 2.1 69 0.8 %s" % (t + 6.6, LOGO_GAIN, LOGO_VOICE)))
    ev.append((t, "end %.3f" % (t + 11.2)))  # 消えきった背景を少し残す
    ev.sort(key=lambda e: e[0])
    return "\n".join(line for _, line in ev) + "\n", t + 11.2


def find_ffmpeg(arg):
    if arg:
        return arg
    if os.environ.get("FFMPEG"):
        return os.environ["FFMPEG"]
    try:
        import imageio_ffmpeg
        return imageio_ffmpeg.get_ffmpeg_exe()
    except ImportError:
        pass
    return shutil.which("ffmpeg")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("--ffmpeg")
    ap.add_argument("--audio", action="store_true", help="音だけを書き出す（音量の確認用）")
    ap.add_argument("--jobs", type=int, default=max(1, min(12, (os.cpu_count() or 2) // 2)), help="コマを分けて同時に描く数")
    a = ap.parse_args()
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    text, length = script()
    path = os.path.join(out, "promo_script.txt")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("# DF-8 紹介動画の台本（tools/make_promo.py が書いたもの）\n" + text)
    exe = os.path.join(ROOT, "build", "Release", "DF8PromoRender.exe")
    if a.audio:
        subprocess.run([exe, path, out, "0", "0"], check=True)
        return
    shutil.rmtree(os.path.join(out, "frames"), ignore_errors=True)
    procs = [subprocess.Popen([exe, path, out, str(i), str(a.jobs)]) for i in range(a.jobs)]
    if any([p.wait() for p in procs]):
        sys.exit("DF8PromoRender failed")
    ff = find_ffmpeg(a.ffmpeg)
    if not ff:
        sys.exit("ffmpeg not found (pip install imageio-ffmpeg, or pass --ffmpeg)")
    mp4 = os.path.join(out, "DF-8_intro.mp4")
    subprocess.run([ff, "-y", "-loglevel", "error", "-framerate", "30", "-i", os.path.join(out, "frames", "%05d.jpg"),
                    "-i", os.path.join(out, "audio.wav"), "-c:v", "libx264", "-preset", "slow", "-crf", "18",
                    "-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart", "-shortest", mp4],
                   check=True)
    print("%s  (%.1f s)" % (mp4, length))


if __name__ == "__main__":
    main()
