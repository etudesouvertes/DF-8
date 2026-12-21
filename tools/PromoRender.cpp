// 紹介動画の書き出し（BZ-16 の BZ_SCRIPT と同じく、台本どおりに本物の音源と画面で鳴らす）。
// 使い方: DF8PromoRender <台本> <出力フォルダー>
//   出力: frames/00000.jpg …（30 コマ/秒）と audio.wav（48 kHz、24 bit、ピークを -1 dBFS に）
// 台本は 1 行 1 命令（# 以降は無視。時刻は秒）:
//   size <幅> <高さ>                 画面の下に足す字幕の帯を含めた大きさ（画面は幅 1260 で、帯は残りの高さ）
//   voice <時刻> <音色のファイル名>   Voices/Factory か tools/promo の音色を読み込む（鳴っている音は止める）
//   on <時刻> <ノート> <強さ 0〜1>   / off <時刻> <ノート>
//   cap <時刻> <大きい行>|<小さい行>  字幕を替える（空なら消す）
//   gain <時刻> <dB>                 書き出す音の音量（0.15 秒かけて変える。音色ごとの大きさをそろえる）
//   sting <時刻> <dB> <長さ> <ノート> <強さ> <音色のファイル名>   サウンドロゴ: 新しく作った DF-8 で 1 音鳴らして重ねる
//                                    （発振器は回り続けるので、本編の音源で鳴らすと位相の並びで毎回大きさが変わる。
//                                     新しく作れば、何度鳴らしても同じ音になる）。gain は効かない
//   title <時刻> <終わりの時刻> <大きい行>|<小さい行>   画面全体に重ねる表題（前後 0.5 秒で溶ける）
//   list <時刻> <終わりの時刻> <見出し>|<行>|<行>…     画面全体に重ねる一覧（同じ）
//   logo <時刻> <終わりの時刻> <製品名>|<説明>   オープニング（AD-6・BZ-16 と同じ）: Études ouvertes のマークを
//                                    描き、0.9 秒で青い点（サウンドロゴの音はここに合わせる）、2.1 秒から製品名。最後の 0.45 秒で溶ける
//   ending <時刻> <終わりの時刻> <製品名>|<説明>   終わりの表題（同じ）: 0.5 秒で背景が入り、マークと製品名。0.2 秒で青い点
//                                    （サウンドロゴの音はここに合わせる）。最後の 0.6 秒でマークと字が消え、背景だけが残る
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

struct Event { double t; int kind; int note = 0; float vel = 0.0f; juce::String text; double t2 = 0.0; float db = 0.0f; };

// サウンドロゴを鳴らす、本編とは別の DF-8
struct StingPlayer
{
    std::unique_ptr<DF8Processor> proc;
    float gain = 1.0f;
    int offAt = 0, endAt = 0, note = 0;
};
enum { Voice, On, Off, Cap, Title, List, Gain, Page, Sting };

struct Overlay { double t0, t1; juce::StringArray lines; bool title; bool logo = false; bool ending = false; };

juce::File repoRoot()
{
    auto d = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
    while (d.exists() && ! d.getChildFile ("Voices").getChildFile ("Factory").isDirectory())
        d = d.getParentDirectory();
    return d;
}

float ease (double x)
{
    x = juce::jlimit (0.0, 1.0, x);
    return (float) (x * x * (3.0 - 2.0 * x));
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

// AD-6・BZ-16 の紹介動画と同じオープニング（色・字・マークの形と時刻をそろえる。あちらは 1080 角なので、縦の位置だけ合わせる）
namespace Brand
{
const juce::Colour bg (0xff1b1d23), ring (0xffe8e8ec), dot (0xff6cc4ff);

void text (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& s, float y, float px, const char* face, juce::Colour c)
{
    g.setColour (c);
    g.setFont (juce::FontOptions (face, 10.0f, juce::Font::plain).withPointHeight (px));
    g.drawText (s, juce::Rectangle<float> (0.0f, y - px, (float) area.getWidth(), px * 2.0f), juce::Justification::centred);
}

// Études ouvertes のマーク（100 単位の図を size に合わせる）。輪は右から時計回りに 270 度まで描かれていく
void mark (juce::Graphics& g, float cx, float cy, float size, float ringProgress, float dotProgress, float alpha)
{
    const float k = size / 100.0f, ox = cx - 50.0f * k, oy = cy - 50.0f * k;
    if (const float sweep = ease (ringProgress); sweep > 0.0f)
    {
        juce::Path arc;
        arc.addCentredArc (ox + 48.5f * k, oy + 51.5f * k, 28.0f * k, 28.0f * k, 0.0f,
                           juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi + 1.5f * juce::MathConstants<float>::pi * sweep, true);
        g.setColour (ring.withAlpha (alpha));
        g.strokePath (arc, juce::PathStrokeType (9.0f * k, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    if (const float r = 5.5f * k * ease (dotProgress); r > 0.0f)
    {
        g.setColour (dot.withAlpha (alpha));
        g.fillEllipse (ox + 71.5f * k - r, oy + 28.5f * k - r, 2.0f * r, 2.0f * r);
    }
}
} // namespace Brand

// 終わりの表題（AD-6 の終わりと同じ）
void drawEnding (juce::Graphics& g, juce::Rectangle<int> area, const Overlay& o, double t)
{
    using namespace Brand;
    const double u = t - o.t0, len = o.t1 - o.t0;
    g.setColour (bg.withAlpha (ease (u / 0.5)));
    g.fillRect (area);
    const float a = ease (u / 0.5) * (1.0f - ease ((u - (len - 0.6)) / 0.6));
    const float cx = (float) area.getCentreX(), cy = (float) area.getCentreY();
    mark (g, cx, cy - 160.0f, 220.0f, (float) ((u - 0.05) / 0.6), (float) ((u - 0.2) / 0.25), a);
    text (g, area, o.lines[0], cy + 70.0f, 120.0f, "Segoe UI Semilight", ring.withAlpha (a));
    text (g, area, o.lines[1], cy + 175.0f, 38.0f, "Segoe UI Light", ring.withAlpha (a));
}

void drawLogo (juce::Graphics& g, juce::Rectangle<int> area, const Overlay& o, double t)
{
    using namespace Brand;
    const double u = t - o.t0, len = o.t1 - o.t0;
    const float fadeOut = 1.0f - ease ((u - (len - 0.45)) / 0.45);
    g.setColour (bg.withAlpha (fadeOut));
    g.fillRect (area);
    const float cx = (float) area.getCentreX(), cy = (float) area.getCentreY();
    // マークと会社名（1.85 秒から消える）
    if (const float out1 = 1.0f - ease ((u - 1.85) / 0.25); out1 > 0.0f)
    {
        mark (g, cx, cy - 70.0f, 330.0f, (float) ((u - 0.05) / 0.8), (float) ((u - 0.85) / 0.25), out1);
        text (g, area, juce::String::fromUTF8 ("\xc3\x89tudes ouvertes"), cy + 220.0f, 54.0f, "Segoe UI Light", ring.withAlpha (ease ((u - 1.15) / 0.45) * out1));
    }
    // 製品名
    if (const float a2 = ease ((u - 2.1) / 0.45) * fadeOut; a2 > 0.0f)
    {
        text (g, area, o.lines[0], cy - 60.0f, 120.0f, "Segoe UI Semilight", ring.withAlpha (a2));
        text (g, area, o.lines[1], cy + 50.0f, 38.0f, "Segoe UI Light", ring.withAlpha (a2));
        text (g, area, juce::String::fromUTF8 ("by \xc3\x89tudes ouvertes"), cy + 120.0f, 30.0f, "Segoe UI Light", ring.withAlpha (0.6f * a2));
    }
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
    const auto promoVoices = repoRoot().getChildFile ("tools").getChildFile ("promo");  // 動画だけで使う音色（サウンドロゴ）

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
        else if (cmd == "sting")
            ev.push_back ({ t, Sting, tok[3].getIntValue(), (float) tok[4].getDoubleValue(), tail (5), tok[2].getDoubleValue(), (float) tok[1].getDoubleValue() });
        else if (cmd == "title" || cmd == "list" || cmd == "logo" || cmd == "ending")
            overlays.push_back ({ t, tok[1].getDoubleValue(), juce::StringArray::fromTokens (tail (2), "|", ""),
                                  cmd == "title", cmd == "logo", cmd == "ending" });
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
    std::vector<StingPlayer> stings;
    auto voiceFile = [&] (const juce::String& name)
    {
        auto file = factory.getChildFile (name + ".df8");
        return file.existsAsFile() ? file : promoVoices.getChildFile (name + ".df8");
    };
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
                    if (! proc.loadVoice (voiceFile (e.text), msg))
                    {
                        std::cout << "cannot load " << e.text << ": " << msg << "\n";
                        return 1;
                    }
                    ed.updateVoiceLabel();
                }
                else if (e.kind == Sting)
                {
                    StingPlayer s;
                    s.proc = std::make_unique<DF8Processor>();
                    s.proc->setRateAndBufferSizeDetails (kRate, kBlock);
                    s.proc->prepareToPlay (kRate, kBlock);
                    juce::String msg;
                    if (! s.proc->loadVoice (voiceFile (e.text), msg))
                    {
                        std::cout << "cannot load " << e.text << ": " << msg << "\n";
                        return 1;
                    }
                    s.gain = juce::Decibels::decibelsToGain (e.db);
                    s.note = e.note;
                    s.offAt = pos + (int) (e.t2 * kRate);
                    s.endAt = s.offAt + (int) (8.0 * kRate);  // 余韻とリバーブが消えるまで
                    s.proc->keyboardState.noteOn (1, e.note, e.vel);
                    stings.push_back (std::move (s));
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
            for (auto& s : stings)
            {
                if (pos >= s.endAt) continue;
                if (pos >= s.offAt && s.offAt >= 0)
                {
                    s.proc->keyboardState.noteOff (1, s.note, 0.0f);
                    s.offAt = -1;
                }
                block.clear();
                midi.clear();
                s.proc->processBlock (block, midi);
                if (pos + n <= all.getNumSamples())
                    for (int c = 0; c < 2; ++c)
                        all.addFrom (c, pos, block, c, 0, n, s.gain);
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
                if (o.logo || o.ending)
                {
                    if (t >= o.t0 && (t < o.t1 || o.ending))  // 終わりの表題のあとは背景のまま
                        (o.logo ? drawLogo : drawEnding) (g, { 0, 0, width, height }, o, t);
                }
                else if (const float a = fade (t, o.t0, o.t1); a > 0.0f)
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
