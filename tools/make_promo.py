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
    ("EL Laser Harp", "Elka style", "EL Laser Harp  -  Synthex lead with echo and hall", "arp", 4.5),
    ("AR String Ensemble", "ARP style", "AR String Ensemble  -  Solina-style strings, 3-phase ensemble", "pad2", 1.5),
    ("CR Roadrunner EP", "Crumar style", "CR Roadrunner EP  -  electric piano with tremolo", "comp", 1.0),
    ("OS Screaming Lead", "OSCar style", "OS Screaming Lead  -  dual filter and overdrive", "lead", 0.0),
    ("CH Ring Bell", "Rhodes Chroma style", "CH Ring Bell  -  ring-modulated bell, velocity-sensitive", "arp2", 5.5),
    ("KA AX60 Pad", "Kawai / Akai style", "KA AX60 Pad  -  pulse-width sweep, chorus and hall", "pad", 0.0),
]
SEG = 4.4  # 1 音色の長さ（秒）。最後の 0.5 秒は余韻
SCOPE_SEG = 11.0  # Scope ページの場面の長さ（秒）
# サウンドロゴ（tools/promo の音色。8 声を 1 つの A4 に重ねる）と、オープニング・終わりの表題
LOGO_VOICE = "Sound Logo"
LOGO_GAIN = 3.0  # 本編より少し大きく（AD-6 と同じ）。新しく作った DF-8 で鳴らすので、冒頭と終わりは同じ音になる
LOGO_TITLE = "DF-8|8-Voice Analog Modelling Polysynth"

# C マイナーの和音（MIDI ノート）
Cm9 = [48, 55, 58, 62, 63]
Abmaj7 = [44, 51, 55, 60, 63]
Fm9 = [41, 48, 51, 55, 56]
Bb6 = [46, 53, 55, 58, 62]


def phrase(kind, t0, ev):
    b = BEAT

    def note(t, n, dur, vel=0.8):
        ev.append((t0 + t, "on %.4f %d %.2f" % (t0 + t, n, vel)))
        ev.append((t0 + t + dur, "off %.4f %d" % (t0 + t + dur, n)))

    def chord(t, ns, dur, vel=0.7):
        for i, n in enumerate(ns):
            note(t + i * 0.008, n, dur, vel)

    if kind in ("lead", "lead2", "lead3"):
        mel = {"lead": [(0, 1, 72), (1, .5, 75), (1.5, .5, 77), (2, 1.5, 79), (3.5, .5, 77), (4, .75, 75), (4.75, .25, 74), (5, 1.5, 72)],
               "lead2": [(0, .5, 67), (.5, .5, 70), (1, 1, 72), (2, .5, 75), (2.5, .5, 72), (3, 1, 70), (4, 2.5, 67)],
               "lead3": [(0, 1.5, 63), (1.5, .5, 65), (2, 1, 67), (3, .5, 70), (3.5, .5, 67), (4, 2.5, 65)]}[kind]
        for st, ln, n in mel:
            note(st * b, n, ln * b * 0.98 + 0.02, 0.85)  # 少し重ねてレガート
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
            note(i * 0.5 * b, n, 0.42 * b, 0.95 if i % 4 == 0 else 0.75)
    elif kind == "fx":
        note(0, 60, 1.6, 0.8)
        note(1.9, 67, 1.6, 0.8)
    elif kind in ("arp", "arp2"):
        seq = [60, 63, 67, 72, 75, 72, 67, 63, 56, 60, 63, 68, 72, 68] if kind == "arp" else [72, 79, 75, 84, 77, 72, 79, 87]
        step = 0.5 if kind == "arp" else 0.75
        for i, n in enumerate(seq):
            note(i * step * b, n, step * b * 0.9, 0.6 + 0.3 * ((i * 7) % 5) / 4)
    elif kind == "comp":
        for st, ln, c in [(0, 1.4, Cm9), (1.5, .4, Cm9), (2, 1.4, Abmaj7), (3.5, .4, Abmaj7), (4, 2.5, Fm9)]:
            chord(st * b, [n + 12 for n in c], ln * b, 0.75)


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
    ev.append((t, "page %.3f off" % t))
    # 機能の一覧（Synthex Pad の和音の上に）。終わりの表題の背景が入りきるまで残す
    ev.append((t, "voice %.3f EL Synthex Pad" % t))
    ev.append((t, "gain %.3f 2.5" % t))
    ev.append((t, "cap %.3f |" % t))
    for t0, t1, c in [(0.1, 3.2, Cm9), (3.3, 5.6, Abmaj7)]:
        for n in c:
            ev.append((t + t0, "on %.3f %d 0.6" % (t + t0, n)))
            ev.append((t + t1, "off %.3f %d" % (t + t1, n)))
    ev.append((t, "list %.3f %.3f What's inside|217 factory voices in 14 vintage styles|Ladder and SEM filters, high-pass, poly mod, ring modulator"
                  "|LFO delay and tremolo, unison, glide, analog drift|Chorus, Ensemble, delay, spring / plate / hall reverb"
                  "|Voice library: banks, categories, tags, search|Output scope with a 3D waterfall view|VST3 and Standalone for Windows" % (t + 0.2, t + 6.9)))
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
    a = ap.parse_args()
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    text, length = script()
    path = os.path.join(out, "promo_script.txt")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("# DF-8 紹介動画の台本（tools/make_promo.py が書いたもの）\n" + text)
    exe = os.path.join(ROOT, "build", "Release", "DF8PromoRender.exe")
    subprocess.run([exe, path, out], check=True)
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
