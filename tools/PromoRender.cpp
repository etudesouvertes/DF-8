// 紹介動画の書き出し（BZ-16 の BZ_SCRIPT と同じく、台本どおりに本物の音源と画面で鳴らす）。
// 使い方: DF8PromoRender <台本> <出力フォルダー> [<何番目> <いくつに分けるか>]
//   コマを分けて同時に描くとき: 0 番目から。どれも頭から鳴らし、自分の受け持ちのコマだけ描く（音は 0 番目が書く）。
//   分ける数が 0 なら、コマは描かずに音だけ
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
//   page <時刻> off|2d|3d|arp|fx     ページを開く（2d・3d は Scope）/ 閉じる
//   init <時刻>                      全部の値を初期値に（鳴っている音は止める）
//   set <時刻> <ID> <値>             値を替える（矢印は出さない。値はつまみに出る文字: 50%、1.4 kHz、Saw など）
//   turn <時刻> <終わりの時刻> <ID> <値>   矢印がつまみを回して、値をなめらかに動かす
//   pick <時刻> <ID> <値>            矢印がメニュー・ボタン・FX の箱をクリックして、値を選ぶ
//   click <時刻> <ボタンの字>        矢印が上の帯の Arp・FX・Init を押す
//   step <時刻> <終わりの時刻> vel|gate|oct|play <値>,<値>,…   矢印が Arp の並びを 1 拍目からなぞる（play は 1 か 0）
//     矢印は次の操作の 0.7 秒前から動き始める。動かした値は、その部品のそばに大きく出す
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
enum { Voice, On, Off, Cap, Title, List, Gain, Page, Sting, Init, Set };

// 矢印の操作（台本の turn・pick・click・step）
struct Action
{
    enum Kind { Turn, Pick, Click, Step } kind;
    double t0, t1;
    juce::String id, text;
    std::vector<float> values {};  // Step: 拍ごとの値（つまみの単位）
    float from = 0.0f, to = 0.0f;  // Turn: 0〜1 の値
    bool started = false, done = false;
    int nextStep = 0;
};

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

juce::RangedAudioParameter* findParam (DF8Processor& p, const juce::String& id)
{
    auto* prm = p.apvts.getParameter (id);
    if (prm == nullptr)
    {
        std::cout << "unknown parameter: " << id << "\n";
        std::exit (1);
    }
    return prm;
}

float parseNorm (juce::RangedAudioParameter& prm, const juce::String& text)
{
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (&prm); c != nullptr && ! c->choices.contains (text))
    {
        std::cout << "unknown choice: " << prm.getParameterID() << " " << text << "\n";
        std::exit (1);
    }
    return static_cast<juce::AudioProcessorParameter&> (prm).getValueForText (text);
}

// 見えている部品を、条件で探す（あとに見つかったほうを返す: FX のページの部品は、いつもの段より後ろにある）
juce::Component* findShown (juce::Component& parent, const std::function<bool (juce::Component&)>& match)
{
    juce::Component* found = nullptr;
    for (auto* c : parent.getChildren())
    {
        if (! c->isVisible()) continue;
        if (match (*c)) found = c;
        else if (auto* inner = findShown (*c, match)) found = inner;
    }
    return found;
}

int laneIndex (const juce::String& id) { return juce::StringArray { "vel", "gate", "oct", "play" }.indexOf (id); }

// 操作する部品の場所（画面の座標）。見えていなければ空
juce::Rectangle<int> targetArea (DF8Editor& ed, const Action& a, double t)
{
    if (a.kind == Action::Step)
    {
        auto& grid = ed.getArpPage().getGrid();
        if (! ed.isArpShown()) return {};
        const double x = juce::jlimit (0.0, 0.999, (t - a.t0) / (a.t1 - a.t0)) * (double) a.values.size();
        return ed.getLocalArea (&grid, grid.cell (laneIndex (a.id), (int) x).toNearestInt());
    }
    juce::Component* c = nullptr;
    if (a.kind == Action::Click)
        c = findShown (ed, [&a] (juce::Component& x) { auto* b = dynamic_cast<juce::TextButton*> (&x); return b != nullptr && b->getButtonText() == a.text; });
    else
    {
        if (ed.isFxShown())
            for (int i = 0; i < FxFlow::kBlocks; ++i)
                if (a.id == paramDefs()[(size_t) FxFlow::block (i).onParam].id)
                    return ed.getLocalArea (&ed.getFxFlow(), ed.getFxFlow().boxArea (i));
        // 部品は説明（ツールチップ）で見分ける。いつもの段はパラメーターの正式名、Arp のページは説明の文
        juce::String tip;
        for (const auto& d : paramDefs())
            if (a.id == d.id) tip = d.name;
        for (auto [id, start] : { std::pair { "arpOn", "Turn the arpeggiator" }, { "arpMode", "Order of the notes" }, { "arpOct", "Number of octaves" },
                                  { "arpRate", "Length of one step" }, { "arpLen", "Number of steps" }, { "arpSwing", "Delay every second" } })
            if (a.id == id) tip = start;
        c = findShown (ed, [&tip] (juce::Component& x)
        {
            auto* tc = dynamic_cast<juce::TooltipClient*> (&x);
            return tc != nullptr && (tip.contains (" ") && tip.length() > 16 ? tc->getTooltip().startsWith (tip) : tc->getTooltip() == tip);
        });
    }
    if (c == nullptr) return {};
    auto r = ed.getLocalArea (c, c->getLocalBounds());
    return dynamic_cast<juce::Slider*> (c) != nullptr ? r.withTrimmedBottom (16) : r;  // つまみの値の欄は除く
}

// 矢印の先の場所。つまみは値に合わせて上下に、Arp の並びは値の高さに
juce::Point<float> cursorAt (DF8Editor& ed, const Action& a, double t, float value)
{
    const auto r = targetArea (ed, a, t).toFloat();
    if (r.isEmpty()) return { -1.0f, -1.0f };
    if (a.kind == Action::Turn) return r.getCentre().translated (4.0f, 8.0f - (value - a.from) * 46.0f);
    if (a.kind == Action::Step)
    {
        const auto k = (size_t) juce::jlimit (0, (int) a.values.size() - 1, (int) ((t - a.t0) / (a.t1 - a.t0) * (double) a.values.size()));
        const float v = a.values[k], n = laneIndex (a.id) == pid::laneOct ? (v + 2.0f) / 4.0f : laneIndex (a.id) == pid::lanePlay ? 0.5f : v;
        return { r.getCentreX(), r.getBottom() - 3.0f - n * (r.getHeight() - 6.0f) };
    }
    return r.getCentre().translated (6.0f, 3.0f);
}

void drawCursor (juce::Graphics& g, juce::Point<float> p, bool pressed, float alpha)
{
    if (pressed)
    {
        g.setColour (col::red.withAlpha (0.28f * alpha));
        g.fillEllipse (juce::Rectangle<float> (40.0f, 40.0f).withCentre (p));
    }
    juce::Path path;
    path.startNewSubPath (0, 0);
    for (auto q : { juce::Point<float> { 0, 25 }, { 5.8f, 19.6f }, { 9.8f, 28.6f }, { 14.0f, 26.8f }, { 10.2f, 18.0f }, { 18.0f, 17.6f } })
        path.lineTo (q);
    path.closeSubPath();
    path.applyTransform (juce::AffineTransform::translation (p));
    g.setColour (juce::Colours::white.withAlpha (alpha));
    g.strokePath (path, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved));
    g.setColour (col::ink.withAlpha (alpha));
    g.fillPath (path);
}

// 動かしている部品の枠と、名前と値の札（部品の上に。上に置けなければ下に）
void drawTag (juce::Graphics& g, juce::Rectangle<int> target, const juce::String& name, const juce::String& value, float alpha, int width)
{
    const auto r = target.toFloat().expanded (4.0f);
    g.setColour (col::red.withAlpha (alpha));
    g.drawRoundedRectangle (r, 8.0f, 2.5f);
    const juce::Font small (juce::FontOptions (17.0f)), big (juce::FontOptions (25.0f, juce::Font::bold));
    const float wn = juce::GlyphArrangement::getStringWidth (small, name), wv = juce::GlyphArrangement::getStringWidth (big, value);
    const float w = wn + wv + 38.0f, h = 38.0f;
    const float x = juce::jlimit (8.0f, (float) width - w - 8.0f, r.getCentreX() - w * 0.5f);
    const float y = r.getY() - h - 8.0f < 4.0f ? r.getBottom() + 8.0f : r.getY() - h - 8.0f;
    const juce::Rectangle<float> tag (x, y, w, h);
    g.setColour (col::ink.withAlpha (0.94f * alpha));
    g.fillRoundedRectangle (tag, 8.0f);
    g.setColour (juce::Colour (0xffb9c1c7).withAlpha (alpha));
    g.setFont (small);
    g.drawText (name, tag.withTrimmedLeft (13.0f).withWidth (wn + 4.0f), juce::Justification::centredLeft, false);
    g.setColour (juce::Colours::white.withAlpha (alpha));
    g.setFont (big);
    g.drawText (value, tag.withTrimmedLeft (23.0f + wn).withWidth (wv + 6.0f), juce::Justification::centredLeft, false);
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
    Lang::set (Lang::Id::en, false);  // 画面は英語で（OS の言語に左右されないように）
    FactoryVoices::autoInstallEnabled() = false;  // 本物の Documents に書き出さない
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const auto script = cwd.getChildFile (argv[1]);
    const auto out = cwd.getChildFile (argv[2]);
    const auto frames = out.getChildFile ("frames");
    const int part = argc > 4 ? juce::String (argv[3]).getIntValue() : 0, parts = argc > 4 ? juce::String (argv[4]).getIntValue() : 1;
    if (argc <= 4)
        frames.deleteRecursively();  // 分けて描くときは、呼ぶ側（make_promo.py）が先に空にする
    frames.createDirectory();
    VoiceFile::folderOverride() = out.getChildFile ("Voices");
    AppSettings::fileOverride() = out.getChildFile ("settings" + juce::String (part) + ".json");
    const auto factory = repoRoot().getChildFile ("Voices").getChildFile ("Factory");
    const auto promoVoices = repoRoot().getChildFile ("tools").getChildFile ("promo");  // 動画だけで使う音色（サウンドロゴ）

    // 台本
    std::vector<Event> ev;
    std::vector<Overlay> overlays;
    std::vector<Action> actions;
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
        else if (cmd == "init") ev.push_back ({ t, Init });
        else if (cmd == "set") ev.push_back ({ t, Set, 0, 0.0f, tail (1) });
        else if (cmd == "turn") actions.push_back ({ Action::Turn, t, tok[1].getDoubleValue(), tok[2], tail (3) });
        else if (cmd == "pick") actions.push_back ({ Action::Pick, t, t + 0.12, tok[1], tail (2) });
        else if (cmd == "click") actions.push_back ({ Action::Click, t, t + 0.12, {}, tail (1) });
        else if (cmd == "step")
        {
            Action a { Action::Step, t, tok[1].getDoubleValue(), tok[2], {} };
            for (const auto& v : juce::StringArray::fromTokens (tok[3], ",", ""))
                a.values.push_back (v.getFloatValue());
            if (laneIndex (a.id) < 0 || a.values.empty() || a.values.size() > (size_t) pid::kArpSteps) { std::cout << "bad step: " << line << "\n"; return 1; }
            actions.push_back (std::move (a));
        }
        else if (cmd == "sting")
            ev.push_back ({ t, Sting, tok[3].getIntValue(), (float) tok[4].getDoubleValue(), tail (5), tok[2].getDoubleValue(), (float) tok[1].getDoubleValue() });
        else if (cmd == "title" || cmd == "list" || cmd == "logo" || cmd == "ending")
            overlays.push_back ({ t, tok[1].getDoubleValue(), juce::StringArray::fromTokens (tail (2), "|", ""),
                                  cmd == "title", cmd == "logo", cmd == "ending" });
        else { std::cout << "unknown: " << line << "\n"; return 1; }
    }
    std::stable_sort (ev.begin(), ev.end(), [] (const Event& a, const Event& b) { return a.t < b.t; });

    std::stable_sort (actions.begin(), actions.end(), [] (const Action& a, const Action& b) { return a.t0 < b.t0; });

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
    const int firstFrame = parts > 0 ? (int) ((juce::int64) totalFrames * part / parts) : totalFrames;
    const int lastFrame = parts > 0 ? (int) ((juce::int64) totalFrames * (part + 1) / parts) : totalFrames;
    std::vector<StingPlayer> stings;
    auto voiceFile = [&] (const juce::String& name)
    {
        auto file = factory.getChildFile (name + ".df8");
        return file.existsAsFile() ? file : promoVoices.getChildFile (name + ".df8");
    };
    juce::Point<float> cursor { 640.0f, 420.0f }, travelFrom;
    const Action* travelTo = nullptr;
    double travelT = 0.0;
    juce::JPEGImageFormat jpeg;
    jpeg.setQuality (0.95f);

    for (int f = 0; f < (part == 0 ? totalFrames : lastFrame); ++f)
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
                    ed.setArpShown (e.text == "arp");
                    ed.setFxShown (e.text == "fx");
                    ed.setScopeShown (e.text == "2d" || e.text == "3d");
                    if (ed.isScopeShown())
                    {
                        proc.scope3D = e.text == "3d";  // 画面のタイマーはこれに合わせる
                        ed.getScopePage().setView3D (proc.scope3D);
                    }
                }
                else if (e.kind == Init)
                {
                    proc.keyboardState.allNotesOff (1);
                    proc.initVoice();
                    ed.updateVoiceLabel();
                }
                else if (e.kind == Set)
                {
                    auto* prm = findParam (proc, e.text.upToFirstOccurrenceOf (" ", false, false));
                    prm->setValueNotifyingHost (parseNorm (*prm, e.text.fromFirstOccurrenceOf (" ", false, false)));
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
            // 矢印の操作
            for (auto& a : actions)
            {
                if (a.done || t < a.t0) continue;
                const bool first = ! std::exchange (a.started, true);
                if (first && targetArea (ed, a, a.t0).isEmpty())
                {
                    std::cout << "not on screen at " << a.t0 << ": " << a.id << a.text << "\n";
                    return 1;
                }
                a.done = t >= a.t1;
                if (a.kind == Action::Turn)
                {
                    auto* prm = findParam (proc, a.id);
                    if (first) { a.from = prm->getValue(); a.to = parseNorm (*prm, a.text); }
                    prm->setValueNotifyingHost (a.from + (a.to - a.from) * ease ((t - a.t0) / (a.t1 - a.t0)));
                }
                else if (a.kind == Action::Pick && first)
                {
                    auto* prm = findParam (proc, a.id);
                    prm->setValueNotifyingHost (parseNorm (*prm, a.text));
                }
                else if (a.kind == Action::Click && first)
                {
                    if (a.text == "Arp") ed.setArpShown (! ed.isArpShown());
                    else if (a.text == "FX") ed.setFxShown (! ed.isFxShown());
                    else if (a.text == "Init") { proc.initVoice(); ed.updateVoiceLabel(); }
                }
                else if (a.kind == Action::Step)
                {
                    const int upTo = a.done ? (int) a.values.size() - 1 : (int) ((t - a.t0) / (a.t1 - a.t0) * (double) a.values.size());
                    for (; a.nextStep <= upTo && a.nextStep < (int) a.values.size(); ++a.nextStep)
                    {
                        auto* prm = findParam (proc, paramDefs()[(size_t) pid::arpStepId (laneIndex (a.id), a.nextStep)].id);
                        prm->setValueNotifyingHost (prm->convertTo0to1 (a.values[(size_t) a.nextStep]));
                    }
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
        if (ed.isArpShown()) ed.getArpPage().refreshForTest();
        if (ed.isFxShown()) ed.getFxFlow().refreshForTest();
        const double t = (double) f / kFps;

        // 矢印: 操作中はその部品に、次の操作の 0.7 秒前からそこへ動く。操作のない間は消す
        const Action* last = nullptr;
        const Action* coming = nullptr;
        for (const auto& a : actions)
        {
            if (a.t0 <= t) last = &a;
            else { coming = &a; break; }
        }
        float cursorAlpha = 0.0f;
        const bool pressed = last != nullptr && t <= last->t1 + 0.08;
        if (last != nullptr) cursorAlpha = 1.0f - ease ((t - last->t1 - 1.6) / 0.3);
        if (coming != nullptr && coming->t0 - t < 1.0) cursorAlpha = juce::jmax (cursorAlpha, ease ((1.0 - (coming->t0 - t)) / 0.3));
        if (pressed)
        {
            const float v = last->kind == Action::Turn ? findParam (proc, last->id)->getValue() : 0.0f;
            if (const auto p = cursorAt (ed, *last, t, v); p.x >= 0.0f) cursor = p;
            travelTo = nullptr;
        }
        else if (coming != nullptr && coming->t0 - t < 0.7)
        {
            if (std::exchange (travelTo, coming) != coming) { travelFrom = cursor; travelT = t; }
            if (const auto p = cursorAt (ed, *coming, coming->t0, coming->from); p.x >= 0.0f)
                cursor = travelFrom + (p - travelFrom) * ease ((t - travelT) / juce::jmax (0.05, coming->t0 - travelT));
        }

        if (f < firstFrame || f >= lastFrame)
            continue;
        juce::Image img (juce::Image::RGB, width, height, true);
        {
            juce::Graphics g (img);
            g.fillAll (juce::Colour (0xffd5dbe0));
            g.drawImageAt (ed.createComponentSnapshot (ed.getLocalBounds()), (width - ed.getWidth()) / 2, 0);
            // 動かした部品の枠と値（操作が終わって 0.9 秒で消える）
            if (last != nullptr && (last->kind == Action::Turn || last->kind == Action::Pick))
                if (const float a = 1.0f - ease ((t - last->t1 - 0.6) / 0.3); a > 0.0f)
                    if (const auto r = targetArea (ed, *last, t); ! r.isEmpty())
                    {
                        auto* prm = findParam (proc, last->id);
                        drawTag (g, dynamic_cast<juce::AudioParameterFloat*> (prm) != nullptr ? r.withSizeKeepingCentre (juce::jmin (r.getWidth(), 58), r.getHeight()) : r, (last->id.startsWith ("fx") ? prm->getName (40).upToLastOccurrenceOf (" On", false, false) : prm->getName (40)), prm->getCurrentValueAsText(), a, width);
                    }
            if (cursorAlpha > 0.0f)
                drawCursor (g, cursor, pressed, cursorAlpha);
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

    if (part != 0)
        return 0;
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
