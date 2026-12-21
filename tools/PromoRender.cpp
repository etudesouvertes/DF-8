// 紹介動画の書き出し（BZ-16 の BZ_SCRIPT と同じく、台本どおりに本物の音源と画面で鳴らす）。
// 使い方: DF8PromoRender <台本> <出力フォルダー>
//   出力: frames/00000.jpg …（30 コマ/秒）と audio.wav（48 kHz、24 bit、ピークを -1 dBFS に）
// 台本は 1 行 1 命令（# 以降は無視。時刻は秒）:
//   size <幅> <高さ>                 画面の下に足す字幕の帯を含めた大きさ（画面は幅 1260 で、帯は残りの高さ）
//   voice <時刻> <音色のファイル名>   Voices/Factory の音色を読み込む（鳴っている音は止める）
//   on <時刻> <ノート> <強さ 0〜1>   / off <時刻> <ノート>
//   cap <時刻> <大きい行>|<小さい行>  字幕を替える（空なら消す）
//   gain <時刻> <dB>                 書き出す音の音量（0.15 秒かけて変える。音色ごとの大きさをそろえる）
//   title <時刻> <終わりの時刻> <大きい行>|<小さい行>   画面全体に重ねる表題（前後 0.5 秒で溶ける）
//   list <時刻> <終わりの時刻> <見出し>|<行>|<行>…     画面全体に重ねる一覧（同じ）
//   page <時刻> off|2d|3d            Scope ページを開く（2D か 3D で）/ 閉じる
//   end <時刻>                       書き出す長さ
#include "PluginEditor.h"
#include "AppSettings.h"
#include "FactoryVoices.h"
#include <iostream>

namespace
{
constexpr double kRate = 48000.0;
constexpr int kFps = 30, kBlock = 64;

struct Event { double t; int kind; int note = 0; float vel = 0.0f; juce::String text; double t2 = 0.0; };
enum { Voice, On, Off, Cap, Title, List, Gain, Page };

struct Overlay { double t0, t1; juce::StringArray lines; bool title; };

juce::File repoRoot()
{
    auto d = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
    while (d.exists() && ! d.getChildFile ("Voices").getChildFile ("Factory").isDirectory())
        d = d.getParentDirectory();
    return d;
}

float fade (double t, double t0, double t1, double len = 0.5)
{
    if (t < t0 || t > t1) return 0.0f;
    return (float) juce::jlimit (0.0, 1.0, juce::jmin ((t - t0) / len, (t1 - t) / len));
}

void drawCaption (juce::Graphics& g, juce::Rectangle<int> band, const juce::StringArray& cap, float alpha)
{
    g.setColour (juce::Colour (0xff101214));
    g.fillRect (band);
    g.setColour (juce::Colour (0xffe8251a));
    g.fillRect (band.removeFromTop (3));
    auto r = band.reduced (28, 10);
    g.setColour (juce::Colours::white.withAlpha (0.55f));
    g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    g.drawText ("DF-8", r.removeFromRight (120), juce::Justification::centredRight);
    if (cap.isEmpty() || alpha <= 0.0f) return;
    g.setColour (juce::Colours::white.withAlpha (alpha));
    g.setFont (juce::FontOptions (34.0f, juce::Font::bold));
    g.drawText (cap[0], r.removeFromTop (r.getHeight() / 2 + 6), juce::Justification::bottomLeft);
    g.setColour (juce::Colour (0xffb9c1c7).withAlpha (alpha));
    g.setFont (juce::FontOptions (22.0f));
    g.drawText (cap[1], r, juce::Justification::topLeft);
}

void drawOverlay (juce::Graphics& g, juce::Rectangle<int> area, const Overlay& o, float a)
{
    g.setColour (juce::Colour (0xff101214).withAlpha (0.94f * a));
    g.fillRect (area);
    g.setColour (juce::Colours::white.withAlpha (a));
    if (o.title)
    {
        auto r = area.withSizeKeepingCentre (area.getWidth(), 220);
        g.setFont (juce::FontOptions (120.0f, juce::Font::bold));
        g.drawText (o.lines[0], r.removeFromTop (140), juce::Justification::centred);
        g.setColour (juce::Colour (0xffe8251a).withAlpha (a));
        g.fillRect (r.removeFromTop (4).withSizeKeepingCentre (220, 4));
        g.setColour (juce::Colour (0xffd5dbe0).withAlpha (a));
        g.setFont (juce::FontOptions (34.0f));
        g.drawText (o.lines[1], r, juce::Justification::centred);
        return;
    }
    auto r = area.reduced (140, 0).withSizeKeepingCentre (area.getWidth() - 280, 70 + 52 * (o.lines.size() - 1));
    g.setFont (juce::FontOptions (46.0f, juce::Font::bold));
    g.drawText (o.lines[0], r.removeFromTop (70), juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (28.0f));
    for (int i = 1; i < o.lines.size(); ++i)
    {
        auto row = r.removeFromTop (52);
        g.setColour (juce::Colour (0xffe8251a).withAlpha (a));
        g.fillEllipse (row.removeFromLeft (30).withSizeKeepingCentre (10, 10).toFloat());
        g.setColour (juce::Colours::white.withAlpha (a));
        g.drawText (o.lines[i], row, juce::Justification::centredLeft);
    }
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 3)
    {
        std::cout << "usage: DF8PromoRender <script> <outdir>\n";
        return 1;
    }
    juce::ScopedJuceInitialiser_GUI juceInit;
    FactoryVoices::autoInstallEnabled() = false;  // 本物の Documents に書き出さない
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const auto script = cwd.getChildFile (argv[1]);
    const auto out = cwd.getChildFile (argv[2]);
    const auto frames = out.getChildFile ("frames");
    frames.deleteRecursively();
    frames.createDirectory();
    VoiceFile::folderOverride() = out.getChildFile ("Voices");
    AppSettings::fileOverride() = out.getChildFile ("settings.json");
    const auto factory = repoRoot().getChildFile ("Voices").getChildFile ("Factory");

    // 台本
    std::vector<Event> ev;
    std::vector<Overlay> overlays;
    int width = 1260, height = 916;
    double endT = 10.0;
    juce::StringArray lines;
    lines.addLines (script.loadFileAsString());
    for (auto line : lines)
    {
        line = line.upToFirstOccurrenceOf ("#", false, false).trim();
        if (line.isEmpty()) continue;
        const auto cmd = line.upToFirstOccurrenceOf (" ", false, false);
        const auto rest = line.fromFirstOccurrenceOf (" ", false, false).trim();
        juce::StringArray tok;
        tok.addTokens (rest, " ", "");
        tok.removeEmptyStrings();
        const double t = tok[0].getDoubleValue();
        auto tail = [&] (int skip) { auto s = rest; for (int i = 0; i < skip; ++i) s = s.fromFirstOccurrenceOf (" ", false, false).trimStart(); return s; };
        if (cmd == "size") { width = tok[0].getIntValue(); height = tok[1].getIntValue(); }
        else if (cmd == "end") endT = t;
        else if (cmd == "voice") ev.push_back ({ t, Voice, 0, 0.0f, tail (1) });
        else if (cmd == "on") ev.push_back ({ t, On, tok[1].getIntValue(), (float) tok[2].getDoubleValue() });
        else if (cmd == "off") ev.push_back ({ t, Off, tok[1].getIntValue() });
        else if (cmd == "cap") ev.push_back ({ t, Cap, 0, 0.0f, tail (1) });
        else if (cmd == "gain") ev.push_back ({ t, Gain, 0, (float) tok[1].getDoubleValue() });
        else if (cmd == "page") ev.push_back ({ t, Page, 0, 0.0f, tok[1] });
        else if (cmd == "title" || cmd == "list")
            overlays.push_back ({ t, tok[1].getDoubleValue(), juce::StringArray::fromTokens (tail (2), "|", ""), cmd == "title" });
        else { std::cout << "unknown: " << line << "\n"; return 1; }
    }
    std::stable_sort (ev.begin(), ev.end(), [] (const Event& a, const Event& b) { return a.t < b.t; });

    DF8Processor proc;
    proc.miniKeyboardShown = true;
    proc.miniScopeShown = true;
    proc.uiScale = 1.0f;
    proc.setRateAndBufferSizeDetails (kRate, kBlock);
    proc.prepareToPlay (kRate, kBlock);
    std::unique_ptr<juce::AudioProcessorEditor> editorPtr { proc.createEditorAndMakeActive() };
    auto& ed = dynamic_cast<DF8Editor&> (*editorPtr);
    ed.setUiScale (1.0f);
    const int uiH = ed.getHeight();

    juce::AudioBuffer<float> block (2, kBlock), all (2, (int) (endT * kRate) + kBlock);
    juce::MidiBuffer midi;
    all.clear();
    size_t next = 0;
    juce::StringArray caption;
    double capTime = -10.0;
    int pos = 0;
    float gain = 1.0f, gainTarget = 1.0f;
    const float gainCoef = 1.0f - std::exp (-1.0f / (0.15f * (float) kRate));
    const int totalFrames = (int) std::ceil (endT * kFps);
    juce::JPEGImageFormat jpeg;
    jpeg.setQuality (0.95f);

    for (int f = 0; f < totalFrames; ++f)
    {
        const int frameEnd = (int) std::llround ((f + 1) * kRate / kFps);
        while (pos < frameEnd)
        {
            const double t = pos / kRate;
            for (; next < ev.size() && ev[next].t <= t; ++next)
            {
                const auto& e = ev[next];
                if (e.kind == On) proc.keyboardState.noteOn (1, e.note, e.vel);
                else if (e.kind == Off) proc.keyboardState.noteOff (1, e.note, 0.0f);
                else if (e.kind == Cap) { caption = juce::StringArray::fromTokens (e.text, "|", ""); capTime = e.t; }
                else if (e.kind == Gain) gainTarget = juce::Decibels::decibelsToGain (e.vel);
                else if (e.kind == Page)
                {
                    ed.setScopeShown (e.text != "off");
                    if (e.text != "off")
                    {
                        proc.scope3D = e.text == "3d";  // 画面のタイマーはこれに合わせる
                        ed.getScopePage().setView3D (proc.scope3D);
                    }
                }
                else if (e.kind == Voice)
                {
                    proc.keyboardState.allNotesOff (1);
                    juce::String msg;
                    if (! proc.loadVoice (factory.getChildFile (e.text + ".df8"), msg))
                    {
                        std::cout << "cannot load " << e.text << ": " << msg << "\n";
                        return 1;
                    }
                    ed.updateVoiceLabel();
                }
            }
            const int n = juce::jmin (kBlock, frameEnd - pos);
            block.setSize (2, n, false, false, true);
            block.clear();
            midi.clear();
            proc.processBlock (block, midi);
            if (pos + n <= all.getNumSamples())
                for (int i = 0; i < n; ++i)
                {
                    gain += (gainTarget - gain) * gainCoef;
                    for (int c = 0; c < 2; ++c)
                        all.setSample (c, pos + i, block.getSample (c, i) * gain);
                }
            pos += n;
        }

        // 1 コマ: 画面（タイマーの代わりに合わせる）、字幕の帯、重ねる表題・一覧
        ed.refreshForTool();
        if (ed.isScopeShown() && f % 3 != 2)  // Scope ページは 20 回/秒（3D の履歴が画面と同じ 3 秒分になるように）
            ed.getScopePage().refreshForTest();
        const double t = (double) f / kFps;
        juce::Image img (juce::Image::RGB, width, height, true);
        {
            juce::Graphics g (img);
            g.fillAll (juce::Colour (0xffd5dbe0));
            g.drawImageAt (ed.createComponentSnapshot (ed.getLocalBounds()), (width - ed.getWidth()) / 2, 0);
            drawCaption (g, { 0, uiH, width, height - uiH }, caption, fade (t, capTime, 1.0e9, 0.35));
            for (const auto& o : overlays)
                if (const float a = fade (t, o.t0, o.t1); a > 0.0f)
                    drawOverlay (g, { 0, 0, width, height }, o, a);
        }
        auto file = frames.getChildFile (juce::String (f).paddedLeft ('0', 5) + ".jpg");
        if (auto os = file.createOutputStream())
            jpeg.writeImageToStream (img, *os);
        if (f % 150 == 0)
            std::cout << "frame " << f << " / " << totalFrames << "\n";
    }

    // 音: ピークを -1 dBFS に
    const float peak = juce::jmax (all.getMagnitude (0, 0, all.getNumSamples()), 1.0e-6f);
    all.applyGain (juce::Decibels::decibelsToGain (-1.0f) / peak);
    auto wavFile = out.getChildFile ("audio.wav");
    wavFile.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (wavFile.createOutputStream().release());
    if (auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (kRate).withNumChannels (2).withBitsPerSample (24)))
    {
        w->writeFromAudioSampleBuffer (all, 0, juce::jmin (all.getNumSamples(), (int) (endT * kRate)));
    }
    std::cout << "frames " << totalFrames << ", peak before normalize " << juce::Decibels::gainToDecibels (peak) << " dB\n";
    return 0;
}
