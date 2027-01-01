#include <typeinfo>
// 音色のライブラリーの検査（DF8LibraryTest）。
// 一時フォルダーだけを使い、本物の Documents\Etudes ouvertes\DF-8 と settings.json には書き込まない。
// 使い方: DF8LibraryTest [作業フォルダー]（省略すると一時フォルダー）。全部通れば終了コード 0
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "FactoryVoices.h"
#include <iostream>

namespace
{
int failures = 0;

void check (const juce::String& name, bool pass, const juce::String& detail = {})
{
    if (! pass)
        ++failures;
    std::cout << (pass ? "OK  " : "NG  ") << name << (detail.isNotEmpty() ? ": " + detail : juce::String()) << "\n";
}

juce::RangedAudioParameter& param (DF8Processor& p, const char* id)
{
    return *p.apvts.getParameter (id);
}

void setValue (DF8Processor& p, const char* id, float value)
{
    auto& rp = param (p, id);
    rp.setValueNotifyingHost (rp.convertTo0to1 (value));
}

// 画面のつまみの操作と同じ（ジェスチャーで囲む）
void turn (DF8Processor& p, const char* id, float value)
{
    auto& rp = param (p, id);
    rp.beginChangeGesture();
    rp.setValueNotifyingHost (rp.convertTo0to1 (value));
    rp.endChangeGesture();
}

float value (DF8Processor& p, const char* id)
{
    return p.apvts.getRawParameterValue (id)->load();
}

std::vector<float> values (DF8Processor& p)
{
    std::vector<float> v;
    for (auto* x : p.getParameters())
        v.push_back (x->getValue());
    return v;
}

float maxDiff (const std::vector<float>& a, const std::vector<float>& b)
{
    float d = a.size() == b.size() ? 0.0f : 1.0f;
    for (size_t i = 0; i < a.size() && i < b.size(); ++i)
        d = juce::jmax (d, std::abs (a[i] - b[i]));
    return d;
}

juce::File shotFolder;  // 画面の図の書き出し先

void shot (juce::Component& c, const char* name)
{
    const auto png = shotFolder.getChildFile (juce::String (name) + ".png");
    png.deleteFile();
    if (auto os = png.createOutputStream())
        juce::PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds()), *os);
    std::cout << "PNG " << png.getFullPathName() << "\n";
}

juce::String writeVoiceText (const juce::String& params, const juce::String& head = "\"format\": \"DF-8 Voice\", \"version\": 1, \"name\": \"T\"")
{
    return "{ " + head + ", \"params\": { " + params + " } }";
}

//==============================================================================
void fileFormatTest (const juce::File& root)
{
    std::cout << "\n== File format, save / load, modified flag, undo ==\n";
    DF8Processor p;
    juce::String msg;

    // 同梱の音色とプログラム一覧
    juce::StringArray names;
    for (int i = 0; i < p.getNumPrograms(); ++i)
        names.add (p.getProgramName (i));
    // Init のあと、同梱の音色がカテゴリーの順、同じカテゴリーの中は名前の順に並ぶ
    bool ordered = names.size() == 1 + (int) FactoryVoices::embedded().size() && names[0] == "Init";
    for (int i = 2; i < names.size(); ++i)
    {
        const auto ca = VoiceFile::categories().indexOf (names[i - 1].upToFirstOccurrenceOf (": ", false, false));
        const auto cb = VoiceFile::categories().indexOf (names[i].upToFirstOccurrenceOf (": ", false, false));
        const auto na = names[i - 1].fromFirstOccurrenceOf (": ", false, false), nb = names[i].fromFirstOccurrenceOf (": ", false, false);
        ordered = ordered && ca >= 0 && cb >= 0 && (ca < cb || (ca == cb && na.compareNatural (nb) < 0));
    }
    check ("Program list = Init + every factory voice, sorted by category then name",
           ordered && names.contains ("Brass: DF SEM Brass") && names.contains ("Bass: DF Ladder Bass"),
           names.joinIntoString (", "));
    check ("Starts with DF SEM Brass, unmodified, no undo history",
           p.getVoiceInfo().name == "DF SEM Brass" && ! p.isVoiceModified() && ! p.canUndo(), p.getVoiceInfo().name);
    check ("DF SEM Brass values come from the file", std::abs (value (p, "fc") - 520.0f) < 0.01f && (int) value (p, "ft") == 2,
           juce::String (value (p, "fc")));

    // DAW で打ち込んだ文字: つまみに出る文字を打ち込むと、同じ値に戻る（VST3 の validator も確かめる）
    {
        int params = 0, bad = 0;
        juce::String firstBad;
        for (auto* ap : p.getParameters())
        {
            if (dynamic_cast<juce::AudioParameterFloat*> (ap) == nullptr)
                continue;
            auto* rp = static_cast<juce::AudioProcessorParameter*> (ap);
            ++params;
            for (int k = 0; k <= 40; ++k)
            {
                const auto text = rp->getText ((float) k / 40.0f, 0);
                const auto back = rp->getText (rp->getValueForText (text), 0);
                if (back != text && ++bad == 1)
                    firstBad = rp->getName (40) + ": " + text + " -> " + back;
            }
        }
        check ("Typed text gives the value back for every knob", params > 100 && bad == 0,
               juce::String (params) + " knobs, " + juce::String (bad) + " bad " + firstBad);
        // 小数点以下は、10 Hz より上では出さない（juce::String (v, 0) は桁を落とさない）
        const auto cutoff = static_cast<juce::AudioProcessorParameter*> (p.apvts.getParameter ("fc"))->getText (0.4f, 0);
        check ("Hz values above 10 show no decimals", cutoff.endsWith (" Hz") && ! cutoff.containsChar ('.'), cutoff);
        auto typed = [&p] (const char* id, const char* text)
        {
            for (auto* ap : p.getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (ap); rp != nullptr && rp->getParameterID() == id)
                    return rp->convertFrom0to1 (rp->getValueForText (text));
            return -999.0f;
        };
        check ("Typed text with other spellings", std::abs (typed ("o1pw", "50%") - 0.5f) < 1e-4f && std::abs (typed ("o1pw", "50") - 0.5f) < 1e-4f
                   && std::abs (typed ("fc", "1.4 kHz") - 1400.0f) < 0.5f && std::abs (typed ("fc", "800") - 800.0f) < 0.5f
                   && std::abs (typed ("aa", "20 ms") - 0.02f) < 1e-4f && std::abs (typed ("aa", "1.5 s") - 1.5f) < 1e-4f
                   && std::abs (typed ("aa", "20") - 0.02f) < 1e-4f && std::abs (typed ("hpf", "off") - 20.0f) < 0.01f
                   && std::abs (typed ("eqLo", "+3 dB") - 3.0f) < 1e-4f && std::abs (typed ("eqLo", "-4.5") + 4.5f) < 1e-4f
                   && std::abs (typed ("chR", "x2") - 0.5f) < 1e-3f && std::abs (typed ("fenv", "-40") + 0.4f) < 1e-4f
                   && typed ("arpG1", "Tie") >= df8::Arpeggiator::kTie && std::abs (typed ("fmo", "Notch") - 0.5f) < 1e-4f,
               juce::String (typed ("aa", "20")) + " " + juce::String (typed ("chR", "x2")));
    }

    int badFactory = 0;
    for (const auto& item : FactoryVoices::embedded())
    {
        VoiceFile::Parsed parsed;
        juce::String error;
        if (! VoiceFile::parse (juce::String::fromUTF8 (item.data, item.size), p, parsed, error)
            || parsed.missing + parsed.invalid + parsed.unknown != 0 || parsed.newerVersion
            || parsed.info.category.isEmpty() || parsed.info.name + VoiceFile::kExtension != item.fileName)
            ++badFactory;
    }
    check ("Every factory voice has all values, a category, and a file name matching its name",
           badFactory == 0 && FactoryVoices::embedded().size() == 266, juce::String (badFactory) + " bad");

    // アルペジエーターを入れた同梱の音色（名前が DF Arp で始まり、タグ Arp が付いている）
    int arpVoices = 0, arpMismatch = 0;
    for (const auto& item : FactoryVoices::embedded())
    {
        const auto v = juce::JSON::parse (juce::String::fromUTF8 (item.data, item.size));
        const bool on = v["params"]["arpOn"].toString() == "On";
        const bool named = item.fileName.startsWith ("DF Arp ");
        bool tagged = false;
        if (const auto* tags = v["tags"].getArray())
            tagged = tags->contains ("Arp");
        arpVoices += on ? 1 : 0;
        arpMismatch += (on != named || on != tagged) ? 1 : 0;
    }
    check ("Arp factory voices: 14, each named DF Arp and tagged Arp", arpVoices == 14 && arpMismatch == 0,
           juce::String (arpVoices) + " on, " + juce::String (arpMismatch) + " mismatched");

    // 同梱の音色を足すときに間違えやすいところ
    juce::StringArray tagWrong, pitchWrong, jumps, notLf;
    for (const auto& item : FactoryVoices::embedded())
    {
        const auto text = juce::String::fromUTF8 (item.data, item.size);
        const auto v = juce::JSON::parse (text);
        const auto q = v["params"];
        const auto* tags = v["tags"].getArray();
        auto tagged = [tags] (const char* t) { return tags != nullptr && tags->contains (t); };
        // 単音で鳴る音色（Mono と Unison）には Mono、Unison には Unison のタグ
        const auto mode = q["vm"].toString();
        if (tagged ("Mono") != (mode != "Poly") || tagged ("Unison") != (mode == "Unison"))
            tagWrong.add (item.fileName);
        // Sync では B の高さが聞こえるので、B は鍵の高さかオクターブ違いに（AR Trill は LFO が半音ずつ上下に動かして、鍵の高さと全音上を行き来する）
        const int semi = (int) q["o2s"];
        if (q["sync"].toString() == "On" && (item.fileName == "AR Trill.df8" ? semi != 1 : semi % 12 != 0))
            pitchWrong.add (item.fileName);
        // Poly は 1 音ごとに左右の場所が変わるので、打楽器は Spread を 30% までに（1 打ごとの動きが 1.2 dB まで）
        if (v["category"].toString() == "Percussion" && mode == "Poly" && (double) q["spr"] > 0.3)
            jumps.add (item.fileName);
        // 改行の種類が変わると中身の指紋も変わり、Documents の音色を書き直してしまう（.gitattributes で LF にそろえる）
        if (text.containsChar ('\r'))
            notLf.add (item.fileName);
    }
    check ("Factory voices: the Mono and Unison tags follow the voice mode", tagWrong.isEmpty(), tagWrong.joinIntoString (", "));
    check ("Factory voices with Sync sound at the key's pitch or octaves of it", pitchWrong.isEmpty(), pitchWrong.joinIntoString (", "));
    check ("Factory drum voices stay in place (Spread 30% at most)", jumps.isEmpty(), jumps.joinIntoString (", "));
    check ("Factory voices use LF line endings", notLf.isEmpty(), juce::String (notLf.size()) + " with CR");

    // 保存して読み直すと同じ値
    p.randomise();
    VoiceFile::Info info;
    info.name = "Round Trip";
    info.category = "Lead";
    info.tags = { "Bright", "My Tag" };
    info.comment = "line 1\nline 2";
    const auto file = root.getChildFile ("Round Trip.df8");
    const bool saved = p.saveVoice (file, info, msg);
    const auto before = values (p);
    check ("Save writes the file and clears the modified flag", saved && file.existsAsFile() && ! p.isVoiceModified(), msg);
    check ("Saved info: created and modified dates", p.getVoiceInfo().created.isNotEmpty() && p.getVoiceInfo().modified.isNotEmpty());
    p.initVoice();
    check ("Init: name Init, all defaults, no file", p.getVoiceInfo().name == "Init" && p.getVoiceFile() == juce::File()
                                                     && std::abs (value (p, "fc") - 1400.0f) < 0.01f);
    const bool loaded = p.loadVoice (file, msg);
    check ("Load gives the same values", loaded && maxDiff (before, values (p)) < 1.0e-4f, juce::String (maxDiff (before, values (p))));
    const auto li = p.getVoiceInfo();
    check ("Load gives the same info", li.name == "Round Trip" && li.category == "Lead" && li.tags == juce::StringArray { "Bright", "My Tag" }
                                           && li.comment == "line 1\nline 2" && p.getVoiceFile() == file,
           li.name + " / " + li.category + " / " + li.tags.joinIntoString (","));
    check ("Load message has no warnings", msg == "Loaded: Round Trip.df8", msg);

    const auto json = juce::JSON::parse (file.loadFileAsString());
    check ("File: format, version, app, choices as text", json.getProperty ("format", {}).toString() == "DF-8 Voice"
                                                              && (int) json.getProperty ("version", 0) == 1
                                                              && json.getProperty ("app", {}).toString().startsWith ("DF-8 ")
                                                              && json.getProperty ("params", {}).getProperty ("ft", {}).isString(),
           json.getProperty ("params", {}).getProperty ("ft", {}).toString());

    // 編集したか（値を戻すと * も消える）
    const float fc = value (p, "fc");
    setValue (p, "fc", 3000.0f);
    const bool modified = p.isVoiceModified();
    setValue (p, "fc", fc);
    check ("Modified after an edit, not after setting it back", modified && ! p.isVoiceModified());

    // 読めないファイル
    VoiceFile::Parsed parsed;
    juce::String error;
    check ("Not JSON is refused", ! VoiceFile::parse ("{ broken", p, parsed, error) && error == "Not readable as JSON", error);
    check ("Other format is refused", ! VoiceFile::parse ("{\"format\": \"Diapason Voice\", \"params\": {}}", p, parsed, error)
                                          && error == "Not a DF-8 voice file", error);
    check ("No params is refused", ! VoiceFile::parse ("{\"format\": \"DF-8 Voice\"}", p, parsed, error) && error == "No parameters", error);

    // 足りない・知らない・読めない値、範囲外、新しい版
    const auto odd = root.getChildFile ("Odd.df8");
    odd.replaceWithText (writeVoiceText ("\"fc\": 99999, \"ft\": \"SEM\", \"o1w\": 2, \"fr\": \"loud\", \"future\": 1",
                                         "\"format\": \"DF-8 Voice\", \"version\": 7, \"name\": \"\""));
    const bool oddLoaded = p.loadVoice (odd, msg);
    check ("Missing values default, unknown ignored, unreadable default, out of range clamped, choice by text or index",
           oddLoaded && std::abs (value (p, "fc") - 20000.0f) < 1.0f && (int) value (p, "ft") == 2 && (int) value (p, "o1w") == 2
               && std::abs (value (p, "fr") - 0.2f) < 1.0e-4f && std::abs (value (p, "o2f") - 7.0f) < 1.0e-4f,
           msg);
    check ("Load message counts them", msg.contains ("newer file format") && msg.contains ("54 missing") && msg.contains ("1 unreadable")
                                           && msg.contains ("1 unknown"), msg);
    check ("Empty name falls back to the file name", p.getVoiceInfo().name == "Odd", p.getVoiceInfo().name);

    // あとから足した Ring（リングモジュレーター）: 前の版のファイルに無くても知らせずに 0 で読む
    {
        const auto noRing = root.getChildFile ("No Ring.df8");
        VoiceFile::Info ri;
        ri.name = "No Ring";
        p.saveVoice (noRing, ri, msg);
        auto v = juce::JSON::parse (noRing.loadFileAsString());
        const bool hadRing = v["params"].getDynamicObject()->hasProperty ("ring");
        v["params"].getDynamicObject()->removeProperty ("ring");
        noRing.replaceWithText (juce::JSON::toString (v));
        setValue (p, "ring", 0.6f);
        const bool ok = p.loadVoice (noRing, msg);
        check ("Ring is saved, and a file without it loads with Ring 0 and no warning",
               hadRing && ok && value (p, "ring") == 0.0f && ! msg.contains ("missing"), msg);
    }

    // Osc B の Key・Freq: 保存して戻り、前の版のファイルに無ければ鍵を追う。Random も鍵を追う音色を作る
    {
        const auto fixed = root.getChildFile ("Fixed B.df8");
        VoiceFile::Info fi;
        fi.name = "Fixed B";
        setValue (p, "o2k", 0);
        setValue (p, "o2hz", 0.5f);
        p.saveVoice (fixed, fi, msg);
        p.randomise();
        const bool random = value (p, "o2k") > 0.5f;
        const bool kept = p.loadVoice (fixed, msg) && value (p, "o2k") < 0.5f && std::abs (value (p, "o2hz") - 0.5f) < 1.0e-3f;
        auto v = juce::JSON::parse (fixed.loadFileAsString());
        for (const char* id : { "o2k", "o2hz" }) v["params"].getDynamicObject()->removeProperty (id);
        fixed.replaceWithText (juce::JSON::toString (v));
        const bool ok = p.loadVoice (fixed, msg);
        check ("Osc B Key and Freq are saved; a file without them, and Random, follow the keyboard",
               random && kept && ok && value (p, "o2k") > 0.5f && ! msg.contains ("missing"), msg);
    }

    // 元に戻す: 読み込みは 1 回分で、音色名とファイルも戻る
    p.clearHistory();
    p.loadVoice (file, msg);
    const auto afterLoad = values (p);
    p.loadVoice (odd, msg);
    check ("Undo of a load brings back values, name and file",
           p.undo() && maxDiff (afterLoad, values (p)) < 1.0e-6f && p.getVoiceInfo().name == "Round Trip" && p.getVoiceFile() == file
               && ! p.isVoiceModified());
    check ("Redo of a load", p.redo() && p.getVoiceInfo().name == "Odd" && p.getVoiceFile() == odd);
    p.undo();
    const float fcBefore = value (p, "fc");
    turn (p, "fc", 5000.0f);
    const bool turned = p.isVoiceModified();
    check ("A knob gesture is one undo step and marks the voice",
           turned && p.undo() && std::abs (value (p, "fc") - fcBefore) < 0.01f && ! p.isVoiceModified());
    const auto beforeRandom = values (p);
    p.randomise();
    check ("Random is one undo step", p.undo() && maxDiff (beforeRandom, values (p)) < 1.0e-6f);
    p.initVoice();
    check ("Init is one undo step", p.undo() && p.getVoiceInfo().name == "Round Trip");

    // DAW のプログラム
    const int bassProgram = names.indexOf ("Bass: DF Ladder Bass");
    p.setCurrentProgram (bassProgram);
    check ("Choosing a program loads the factory voice", p.getVoiceInfo().name == "DF Ladder Bass" && p.getCurrentProgram() == bassProgram
                                                             && (int) value (p, "vm") == 2, p.getVoiceInfo().name);
    p.setCurrentProgram (0);
    check ("Program 0 is Init", p.getVoiceInfo().name == "Init" && p.getCurrentProgram() == 0);
}

//==============================================================================
void stateTest (const juce::File& root)
{
    std::cout << "\n== DAW state ==\n";
    juce::String msg;
    DF8Processor a;
    VoiceFile::Info info;
    info.name = "State Voice";
    info.category = "Pad";
    info.tags = { "Warm" };
    const auto file = root.getChildFile ("State Voice.df8");
    a.saveVoice (file, info, msg);
    setValue (a, "fr", 0.77f);  // 保存のあとに編集
    a.uiScale = 1.25f;
    a.miniKeyboardShown = ! a.miniKeyboardShown.load();
    a.miniScopeShown = false;
    a.scope3D = true;
    a.setTuning (442.5f);
    juce::MemoryBlock mb;
    a.getStateInformation (mb);

    DF8Processor b;
    b.setStateInformation (mb.getData(), (int) mb.getSize());
    check ("Values come back", maxDiff (values (a), values (b)) < 1.0e-6f);
    check ("Name, category, tags, file and the modified mark come back",
           b.getVoiceInfo().name == "State Voice" && b.getVoiceInfo().category == "Pad" && b.getVoiceInfo().tags == juce::StringArray { "Warm" }
               && b.getVoiceFile() == file && b.isVoiceModified(),
           b.getVoiceInfo().name);
    check ("Window size comes back, history is cleared", std::abs (b.uiScale.load() - 1.25f) < 1.0e-6f && ! b.canUndo());
    check ("Mini Keyboard shown / hidden comes back, and is not left in the parameter state",
           b.miniKeyboardShown.load() == a.miniKeyboardShown.load() && ! b.apvts.state.hasProperty ("miniKeyboard"));
    check ("Mini Scope shown / hidden comes back, and is not left in the parameter state",
           ! b.miniScopeShown.load() && ! b.apvts.state.hasProperty ("miniScope"));
    check ("Scope 2D / 3D comes back, and is not left in the parameter state", b.scope3D.load() && ! b.apvts.state.hasProperty ("scope3D"));
    check ("The tuning comes back, and is not left in the parameter state", b.getTuning() == 442.5f && ! b.apvts.state.hasProperty ("tuning"));
    {
        // 基準ピッチは音色ではない: 音色を切り替えても変わらない。前の版のプロジェクト（値が無い）は 440 Hz
        b.initVoice();
        const bool kept = b.getTuning() == 442.5f;
        auto xml = b.apvts.copyState().createXml();
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary (*xml, old);
        b.setStateInformation (old.getData(), (int) old.getSize());
        check ("A voice does not change the tuning; an older project opens at 440 Hz", kept && b.getTuning() == 440.0f);
        b.setStateInformation (mb.getData(), (int) mb.getSize());
    }
    check ("The .df8 file is not read again (the project keeps its own values)", std::abs (value (b, "fr") - 0.77f) < 1.0e-4f);

    // 前の版の状態（Ring が無い）を読むと、Ring は今の値のままでなく初期値の 0 に
    {
        auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
        for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
            if (e->getStringAttribute ("id") == "ring")
            {
                xml->removeChildElement (e, true);
                break;
            }
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary (*xml, old);
        setValue (b, "ring", 0.6f);
        b.setStateInformation (old.getData(), (int) old.getSize());
        check ("An old state without Ring sets Ring back to 0", value (b, "ring") == 0.0f && std::abs (value (b, "fr") - 0.77f) < 1.0e-4f,
               juce::String (value (b, "ring")));
    }

    // 1.0.0 のプロジェクト（Osc A・B の波形は 0〜3 の番号）: Sine を足したあとも同じ波形で開く。Sine も保存できる
    {
        static const char* const names[] = { "Saw", "Pulse", "Tri", "Saw+Pulse", "Sine" };
        bool same = true;
        for (int w = 0; w < 5; ++w)
        {
            auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
            for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
                if (e->getStringAttribute ("id") == "o1w" || e->getStringAttribute ("id") == "o2w")
                    e->setAttribute ("value", (double) w);
            juce::MemoryBlock state;
            juce::AudioProcessor::copyXmlToBinary (*xml, state);
            b.setStateInformation (state.getData(), (int) state.getSize());
            for (auto* id : { "o1w", "o2w" })
                same = same && (int) value (b, id) == w && b.apvts.getParameter (id)->getCurrentValueAsText() == names[w];
        }
        check ("A project keeps its Osc A / B waves (numbers as in 1.0.0, Sine added last)", same);
        b.setStateInformation (mb.getData(), (int) mb.getSize());
    }

    // DAW のプログラムの番号: 同梱の音色が増えても、選んだプログラムを指し続ける
    {
        const juce::StringArray added { "DF Deep Gong", "DF Glass Pad", "DF Pure Bell", "DF Round Sub", "DF Sine FM EP" };  // 1.0.0 のあとに足した音色
        DF8Processor c, d;
        // number = 保存する番号（-1 ならそのまま）。old = 1.0.0 の状態（ファイル名が無い）
        auto reopen = [&] (int number, bool old)
        {
            juce::MemoryBlock now, changed;
            c.getStateInformation (now);
            auto xml = juce::AudioProcessor::getXmlFromBinary (now.getData(), (int) now.getSize());
            if (number >= 0) xml->setAttribute ("factoryProgram", number);
            if (old) xml->removeAttribute ("factoryProgramFile");
            juce::AudioProcessor::copyXmlToBinary (*xml, changed);
            d.setStateInformation (changed.getData(), (int) changed.getSize());
            return d.getCurrentProgram();
        };
        int before = 0, wrong = 0, bass = 0;
        for (int i = 1; i < c.getNumPrograms(); ++i)
        {
            const auto name = c.getProgramName (i).fromFirstOccurrenceOf (": ", false, false);
            if (name == "DF Ladder Bass") bass = i;
            if (added.contains (name)) { ++before; continue; }
            if (i % 9 == 0 || i == c.getNumPrograms() - 1)
                wrong += reopen (i - before, true) == i ? 0 : 1;
        }
        check ("A 1.0.0 project shows the program that was chosen, whatever its voice is called", before == added.size() && wrong == 0 && reopen (0, true) == 0,
               juce::String (wrong) + " wrong");

        c.setCurrentProgram (bass);
        juce::String message;
        const auto bell = root.getChildFile ("DF Pure Bell.df8");
        for (const auto& item : FactoryVoices::embedded())
            if (item.fileName == bell.getFileName())
                bell.replaceWithData (item.data, (size_t) item.size);
        const bool loaded = c.loadVoice (bell, message);
        bell.deleteFile();
        check ("The chosen program stays after another voice was loaded from the Library", loaded && reopen (-1, false) == bass && d.getVoiceInfo().name == "DF Pure Bell",
               message + " " + d.getProgramName (d.getCurrentProgram()));
        check ("The chosen program is found by its file when the numbers have moved", reopen (bass + 7, false) == bass, d.getProgramName (d.getCurrentProgram()));
    }

    // フィルターの Bypass: 音色にもプロジェクトにも残らず、音色を替えると戻る
    {
        DF8Processor c;
        juce::MemoryBlock off, on;
        c.getStateInformation (off);
        c.filterBypass = true;
        c.getStateInformation (on);
        bool resets = off == on && ! c.isVoiceModified() && ! c.canUndo();
        auto cleared = [&c] { return ! c.filterBypass.exchange (true); };
        c.initVoice();                                              resets = resets && cleared();
        c.randomise();                                              resets = resets && cleared();
        c.setCurrentProgram (5);                                    resets = resets && cleared();
        c.setStateInformation (on.getData(), (int) on.getSize());   resets = resets && cleared();
        { std::unique_ptr<juce::AudioProcessorEditor> ed (c.createEditor()); c.editorBeingDeleted (ed.get()); }
        resets = resets && cleared();
        check ("Filter bypass is not saved, and ends with a new voice, a project or a closed window", resets);
    }

    // ライブラリーより前の状態（"program" だけ）と、旧仮称 Aether-8 の状態
    for (const char* tag : { "DF8", "AETHER" })
    {
        juce::XmlElement xml (tag);
        xml.setAttribute ("program", 4);
        auto* p = xml.createNewChildElement ("PARAM");
        p->setAttribute ("id", "fc");
        p->setAttribute ("value", 850.0);
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary (xml, old);
        DF8Processor c;
        c.setStateInformation (old.getData(), (int) old.getSize());
        check (juce::String ("Old state (") + tag + ") gets the old preset name, not modified, no file",
               c.getVoiceInfo().name == "DF Analog Pad" && ! c.isVoiceModified() && c.getVoiceFile() == juce::File()
                   && std::abs (value (c, "fc") - 850.0f) < 0.01f && c.getCurrentProgram() == 0,
               c.getVoiceInfo().name + " " + juce::String (value (c, "fc")));
    }
}

//==============================================================================
struct V { const char* path; const char* name; const char* category; std::vector<const char*> tags; const char* comment; };

void makeLibrary (DF8Processor& p, const juce::File& root)
{
    root.deleteRecursively();
    root.createDirectory();
    const V voices[] = {
        { "Soft Brass.df8",              "Soft Brass",  "Brass", { "Bright", "Fat" }, "" },
        { "Brass/Big Brass.df8",         "Big Brass",   "Brass", { "Fat" }, "wide unison" },
        { "Brass/old/Old Brass.df8",     "Old Brass",   "Brass", { "WIP" }, "" },
        { "Pads/Warm Pad.df8",           "Warm Pad",    "Pad",   { "Warm", "Slow Attack" }, "" },
        { "Pads/Glass Pad.df8",          "Glass Pad",   "Pad",   { "Bright", "Metallic", "Own Tag" }, "" },
        { "Keys/Clav 1.df8",             "Clav 1",      "Keys",  { "Bright" }, "from the SEM notch" },
        { "Keys/Clav 10.df8",            "Clav 10",     "Keys",  {}, "" },
        { "Keys/Clav 2.df8",             "Clav 2",      "Keys",  {}, "" },
    };
    juce::String msg;
    for (const auto& v : voices)
    {
        p.initVoice();
        VoiceFile::Info info;
        info.name = v.name;
        info.category = v.category;
        for (auto* t : v.tags)
            info.tags.add (t);
        info.comment = v.comment;
        p.saveVoice (root.getChildFile (v.path), info, msg);
    }
    root.getChildFile ("Empty").createDirectory();
    root.getChildFile ("Pads/broken.df8").replaceWithText ("{ broken");
    root.getChildFile ("Pads/readme.txt").replaceWithText ("not a voice");
}

void libraryTest (const juce::File& root)
{
    std::cout << "\n== Library: scan, filter, sort, rewrite, transfer ==\n";
    DF8Processor p;
    makeLibrary (p, root);

    const auto c = VoiceLibrary::scan (root);
    check ("Voices found (broken one counted as unreadable)", c.entries.size() == 8 && c.unreadable == 1,
           juce::String ((int) c.entries.size()) + " / " + juce::String (c.unreadable));
    check ("Banks = folders directly inside (empty ones too)", c.banks == juce::StringArray { "Brass", "Empty", "Keys", "Pads" },
           c.banks.joinIntoString (","));
    auto find = [&] (const char* name) -> const VoiceLibrary::Entry*
    {
        for (const auto& e : c.entries)
            if (e.info.name == name)
                return &e;
        return nullptr;
    };
    check ("Deeper folders belong to their top bank", find ("Old Brass") != nullptr && find ("Old Brass")->bank == "Brass");
    check ("Files directly inside are Unsorted", find ("Soft Brass") != nullptr && find ("Soft Brass")->bank.isEmpty());

    auto names = [&] (const VoiceLibrary::Filter& f, VoiceLibrary::SortColumn col = VoiceLibrary::SortColumn::name, bool fwd = true)
    {
        std::vector<const VoiceLibrary::Entry*> list;
        for (const auto& e : c.entries)
            if (f.matches (e))
                list.push_back (&e);
        VoiceLibrary::sort (list, col, fwd);
        juce::StringArray n;
        for (auto* e : list)
            n.add (e->info.name);
        return n;
    };
    VoiceLibrary::Filter f;
    f.allBanks = false;
    f.bank = "Keys";
    check ("Bank filter, natural name order", names (f) == juce::StringArray { "Clav 1", "Clav 2", "Clav 10" }, names (f).joinIntoString (","));
    f = {};
    f.categories = { "Pad", "Brass" };
    check ("Categories: any of", names (f).size() == 5, names (f).joinIntoString (","));
    f = {};
    f.tags = { "Bright", "Metallic" };
    check ("Tags: all of", names (f) == juce::StringArray { "Glass Pad" }, names (f).joinIntoString (","));
    f = {};
    f.text = "sem NOTCH";
    check ("Search covers the comment, ignores case", names (f) == juce::StringArray { "Clav 1" }, names (f).joinIntoString (","));
    f = {};
    const auto byCat = names (f, VoiceLibrary::SortColumn::category, false);
    check ("Sort by category, reversed (ties by name)", byCat[0] == "Glass Pad" && byCat[1] == "Warm Pad", byCat.joinIntoString (","));

    // 情報欄だけの書き換え
    const auto glass = root.getChildFile ("Pads/Glass Pad.df8");
    auto text = juce::JSON::parse (glass.loadFileAsString());
    text.getDynamicObject()->setProperty ("extra", "keep me");
    glass.replaceWithText (VoiceFile::toText (text));
    const auto paramsBefore = juce::JSON::toString (text.getProperty ("params", {}));
    VoiceFile::Info out;
    const bool rewritten = VoiceLibrary::rewriteInfo (glass, [] (VoiceFile::Info& i) { i.category = "Bell"; i.tags.add ("warm"); });
    const auto after = juce::JSON::parse (glass.loadFileAsString());
    check ("rewriteInfo changes only the info; params and unknown keys stay; tags normalised when read",
           rewritten && VoiceFile::readInfo (glass, out) && out.category == "Bell" && out.tags.contains ("Warm")
               && after.getProperty ("extra", {}).toString() == "keep me"
               && juce::JSON::toString (after.getProperty ("params", {})) == paramsBefore,
           out.tags.joinIntoString (","));

    // コピー・移動
    const auto keys = root.getChildFile ("Keys");
    auto r = VoiceLibrary::transfer (root.getChildFile ("Keys/Clav 2.df8"), keys, false, true);
    check ("Copy into the same bank makes a numbered duplicate with the name inside updated",
           r.ok && r.to.getFileName() == "Clav 3.df8" && r.info.name == "Clav 3" && VoiceFile::readInfo (r.to, out) && out.name == "Clav 3",
           r.to.getFileName());
    r = VoiceLibrary::transfer (root.getChildFile ("Soft Brass.df8"), root.getChildFile ("Brass"), true, false);
    check ("Move into a bank", r.ok && ! root.getChildFile ("Soft Brass.df8").exists() && root.getChildFile ("Brass/Soft Brass.df8").existsAsFile());
    check ("Legal bank names", VoiceLibrary::isLegalBankName ("My Bank") && ! VoiceLibrary::isLegalBankName ("a/b") && ! VoiceLibrary::isLegalBankName (".."));
    VoiceFile::folderOverride() = root;
    check ("Only empty banks can be deleted", VoiceLibrary::isBankEmpty ("Empty") && ! VoiceLibrary::isBankEmpty ("Keys"));
}

//==============================================================================
void factoryTest (const juce::File& root)
{
    std::cout << "\n== Factory voices ==\n";
    VoiceFile::folderOverride() = root.getChildFile ("Voices");
    AppSettings::fileOverride() = root.getChildFile ("settings.json");
    root.deleteRecursively();
    const auto items = FactoryVoices::embedded();
    const auto dir = FactoryVoices::folder();
    check ("First install writes every voice", FactoryVoices::install (items) == (int) items.size() && dir.findChildFiles (juce::File::findFiles, false).size() == (int) items.size());
    check ("Second install writes nothing", FactoryVoices::install (items) == 0);
    dir.getChildFile ("DF Sync Lead.df8").deleteFile();
    const auto bass = dir.getChildFile ("DF Ladder Bass.df8");
    bass.replaceWithText ("edited by the user");
    check ("Deleted voices are not brought back, edited ones are left while the bundled version is the same",
           FactoryVoices::install (items) == 0 && ! dir.getChildFile ("DF Sync Lead.df8").exists() && bass.loadFileAsString() == "edited by the user");
    auto changed = items;
    juce::MemoryBlock newer;
    for (auto& it : changed)
        if (it.fileName == "DF Ladder Bass.df8")
        {
            newer.append (it.data, (size_t) it.size);
            newer.append (" ", 1);
            it.data = static_cast<const char*> (newer.getData());
            it.size = (int) newer.getSize();
        }
    check ("A new bundled version overwrites the user's copy", FactoryVoices::install (changed) == 1 && bass.loadFileAsString().startsWith ("{"));

    // 名前を変えた音色: 前の名前で書き出してあった Documents の Factory
    root.deleteRecursively();
    {
        dir.createDirectory();
        auto* versions = new juce::DynamicObject();
        auto writeOld = [&] (const char* name, const juce::String& bundled, const juce::String& onDisk)
        {
            dir.getChildFile (name).replaceWithText (onDisk);
            versions->setProperty (name, FactoryVoices::fingerprint (bundled.toRawUTF8(), bundled.getNumBytesAsUTF8()));
        };
        writeOld ("SEM Brass.df8", "old brass", "old brass");        // 手を加えていない
        writeOld ("Sync Lead.df8", "old lead", "edited by the user");  // 手を加えた
        writeOld ("Analog Pad.df8", "old pad", "old pad");
        dir.getChildFile ("Analog Pad.df8").deleteFile();             // 消した
        AppSettings::setValue (FactoryVoices::kVersionsKey, juce::var (versions));
    }
    const int written = FactoryVoices::install (items);
    check ("Renamed voices: an untouched old file is replaced, an edited one is kept, a deleted one stays deleted",
           written == (int) items.size() - 1
               && ! dir.getChildFile ("SEM Brass.df8").exists() && dir.getChildFile ("DF SEM Brass.df8").existsAsFile()
               && dir.getChildFile ("Sync Lead.df8").loadFileAsString() == "edited by the user" && dir.getChildFile ("DF Sync Lead.df8").existsAsFile()
               && ! dir.getChildFile ("Analog Pad.df8").exists() && ! dir.getChildFile ("DF Analog Pad.df8").exists(),
           juce::String (written) + " written");
    check ("Renamed voices: the next install changes nothing", FactoryVoices::install (items) == 0 && dir.getChildFile ("Sync Lead.df8").existsAsFile());

    DF8Processor p;
    check ("Startup voice is linked to the Factory file", p.getVoiceFile() == dir.getChildFile (DF8Processor::kStartupVoice), p.getVoiceFile().getFullPathName());
}

//==============================================================================
void editorTest (const juce::File& root)
{
    std::cout << "\n== Editor: Library page, confirm, Save / Save As, Organizer ==\n";
    VoiceFile::folderOverride() = root;
    AppSettings::fileOverride() = root.getChildFile ("settings.json");
    DF8Processor p;
    makeLibrary (p, root);
    p.initVoice();
    juce::String msg;

    DF8Editor::screenForTest() = { 1920.0f, 1040.0f };
    std::unique_ptr<juce::AudioProcessorEditor> editor { p.createEditorAndMakeActive() };
    auto& ed = dynamic_cast<DF8Editor&> (*editor);
    // 小さい画面では、窓が画面に収まるところまで縮む
    DF8Editor::screenForTest() = { 1024.0f, 728.0f };
    ed.setMiniScopeShown (false);
    ed.setMiniKeyboardShown (false);
    ed.setUiScale (1.0f);
    check ("Small screen: the window shrinks to fit it", ed.getWidth() == 1024 && ed.getHeight() == 491,
           juce::String (ed.getWidth()) + " x " + juce::String (ed.getHeight()));
    DF8Editor::screenForTest() = { 1920.0f, 1040.0f };
    // Mini Keyboard: 出すと鍵盤の帯の分だけ窓が高くなり、隠すと元の高さに
    ed.setUiScale (1.0f);
    ed.setMiniScopeShown (false);
    ed.setMiniKeyboardShown (true);
    check ("Mini Keyboard shown: the window is taller by the keyboard strip",
           ed.getHeight() == DF8Editor::kHeight + DF8Editor::kKeysH && ed.getWidth() == DF8Editor::kWidth, juce::String (ed.getHeight()));
    shot (ed, "keyboard_shown");
    ed.setMiniKeyboardShown (false);
    check ("Mini Keyboard hidden: the window is back to its short height",
           ed.getHeight() == DF8Editor::kHeight && ! p.miniKeyboardShown.load(), juce::String (ed.getHeight()));
    shot (ed, "keyboard_hidden");
    // Mini Scope: 出すとその帯の分だけ高くなる。音を流すと波形とスペクトルを描く
    ed.setMiniScopeShown (true);
    check ("Mini Scope shown: the window is taller by the scope strip",
           ed.getHeight() == DF8Editor::kHeight + DF8Editor::kMiniScopeH && ed.getMiniScope().isVisible(), juce::String (ed.getHeight()));
    ed.setMiniKeyboardShown (true);
    check ("Mini Scope and Mini Keyboard shown together",
           ed.getHeight() == DF8Editor::kHeight + DF8Editor::kMiniScopeH + DF8Editor::kKeysH, juce::String (ed.getHeight()));
    {
        std::vector<float> l (4096), r (4096);
        for (int i = 0; i < 4096 * 5; i += 4096)
        {
            for (int k = 0; k < 4096; ++k)
            {
                const double t = (double) (i + k) / 48000.0;
                l[(size_t) k] = (float) (0.4 * std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * t)
                                         + 0.15 * std::sin (2.0 * juce::MathConstants<double>::pi * 660.0 * t));
                r[(size_t) k] = l[(size_t) k];
            }
            p.scopeTap.push (l.data(), r.data(), 4096);
        }
    }
    check ("Mini Scope draws the output it is given", ed.getMiniScope().refreshForTest());
    shot (ed, "mini_scope");
    ed.setMiniScopeShown (false);
    check ("Mini Scope hidden: back to the height with the keyboard only",
           ed.getHeight() == DF8Editor::kHeight + DF8Editor::kKeysH && ! ed.getMiniScope().isVisible() && ! p.miniScopeShown.load(), juce::String (ed.getHeight()));
    ed.setMiniScopeShown (true);

    // Scope のページ: Library と同じ場所に開き、どちらか一方。3D は過去の波形とスペクトルを奥へ重ねる
    ed.setScopeShown (true);
    check ("Scope page opens", ed.isScopeShown() && ! ed.isLibraryShown() && p.scopeShown.load());
    check ("Scope page covers all four rows and the Mini Scope strip, and hides the Mini Scope",
           ! ed.getMiniScope().isVisible() && ed.getScopePage().getBottom() > 4 * 118 + 64 + DF8Editor::kMiniScopeH
               && ed.getHeight() == DF8Editor::kHeight + DF8Editor::kMiniScopeH + DF8Editor::kKeysH,
           juce::String (ed.getScopePage().getBottom()));
    {
        auto& sp = ed.getScopePage();
        std::vector<float> buf (2400);
        double phase = 0.0;
        for (int blk = 0; blk < 70; ++blk)  // 3.5 秒: 音の高さと明るさが変わっていく鋸波
        {
            const double f = 110.0 * std::pow (2.0, blk / 35.0);
            const int harmonics = 2 + blk / 4;
            for (auto& v : buf)
            {
                phase += f / 48000.0;
                float x = 0.0f;
                for (int h = 1; h <= harmonics; ++h)
                    x += (float) (std::sin (2.0 * juce::MathConstants<double>::pi * h * phase) / h);
                v = 0.3f * x;
            }
            p.scopeTap.push (buf.data(), nullptr, (int) buf.size());
            sp.refreshForTest();
        }
        check ("Scope page keeps 3 seconds of history for 3D", sp.getHistorySize() == 60, juce::String (sp.getHistorySize()));
        shot (ed, "scope_2d");
        sp.setView3D (true);
        check ("Scope page switches to 3D", sp.isView3D());
        shot (ed, "scope_3d");
        sp.setView3D (false);
    }
    // Arp のページ: Library と同じ場所（つまみの上の 3 段）に開き、ページはどれか 1 つ
    ed.setArpShown (true);
    check ("Arp page opens, closes the Scope page and brings the Mini Scope back",
           ed.isArpShown() && ! ed.isScopeShown() && p.arpShown.load() && ed.getMiniScope().isVisible());
    {
        std::vector<float> before;
        for (auto* prm : p.getParameters()) before.push_back (prm->getValue());
        auto set = [&p] (int index, float value)
        {
            auto* prm = p.apvts.getParameter (paramDefs()[(size_t) index].id);
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
        };
        set (pid::arpOn, 1);
        set (pid::arpMode, 2);
        set (pid::arpLen, 12);
        set (pid::arpSwing, 0.3f);
        for (int k = 0; k < pid::kArpSteps; ++k)
        {
            set (pid::arpStepId (pid::laneVel, k), k % 4 == 0 ? 1.0f : 0.45f + 0.04f * (float) (k % 7));
            set (pid::arpStepId (pid::laneGate, k), k == 5 ? 1.0f : 0.2f + 0.1f * (float) (k % 6));
            set (pid::arpStepId (pid::laneOct, k), k == 3 ? 1.0f : k == 10 ? -1.0f : k == 7 ? 2.0f : 0.0f);
            set (pid::arpStepId (pid::lanePlay, k), k == 6 || k == 9 ? 0.0f : 1.0f);
        }
        {
            // ページの部品をクリックしても、PC キーボードで弾く鍵盤からキー入力を取らない
            // （クリックした部品が受けないと、JUCE はページの中で入力を受けられる部品を探して渡す）
            auto& page = ed.getArpPage();
            auto traverser = page.createKeyboardFocusTraverser();
            auto* taker = traverser != nullptr ? traverser->getDefaultComponent (&page) : nullptr;
            check ("Clicking the Arp page does not move the keyboard focus away from the Mini Keyboard", taker == nullptr,
                   taker != nullptr ? juce::String (typeid (*taker).name()) + " in " + typeid (*taker->getParentComponent()).name() : juce::String());
        }
        p.arpStepShown = 4;
        ed.getArpPage().refreshForTest();
        check ("Arp page covers the top three rows (like Library)",
               ed.getArpPage().getBounds().getBottom() < 4 * 118 + 64 && ed.getArpPage().getY() < 118 + 64,
               ed.getArpPage().getBounds().toString());
        shot (ed, "arp");
        const int undoBefore = p.getHistoryVersion();
        p.resetArpSteps();
        bool reset = true;
        for (int i = pid::arpStep; i < pid::NUM; ++i)
            reset &= p.getParameters()[i]->getValue() == p.getParameters()[i]->getDefaultValue();
        check ("Reset Steps sets every step back, as one undo step", reset && p.getHistoryVersion() != undoBefore && p.undo()
               && p.getParameters()[pid::arpStepId (pid::laneOct, 3)]->getValue() != p.getParameters()[pid::arpStepId (pid::laneOct, 3)]->getDefaultValue());
        p.arpStepShown = -1;
        for (size_t i = 0; i < before.size(); ++i) p.getParameters()[(int) i]->setValueNotifyingHost (before[i]);
    }
    // FX のページ: Arp と同じ場所に開き、ページはどれか 1 つ。つながりの箱で段を切る / 入れる
    ed.setFxShown (true);
    check ("FX page opens and closes the Arp page", ed.isFxShown() && ! ed.isArpShown() && p.fxShown.load() && ! p.arpShown.load());
    {
        std::vector<float> before;
        for (auto* prm : p.getParameters()) before.push_back (prm->getValue());
        setValue (p, "dsy", 7);    // 1/8D
        setValue (p, "dmd", 1);    // Stereo
        setValue (p, "dmx", 0.3f);
        setValue (p, "dfb", 0.55f);
        setValue (p, "dhc", 6000);
        setValue (p, "dwo", 0.25f);
        setValue (p, "rvt", 2);
        setValue (p, "rvm", 0.25f);
        setValue (p, "rvp", 0.04f);
        setValue (p, "fxCho", 0);
        setValue (p, "fxEq", 1);
        setValue (p, "eqLo", 3);
        setValue (p, "eqMid", -4.5f);
        setValue (p, "eqHi", 2);
        setValue (p, "fxPha", 1);
        setValue (p, "phSt", 2);   // 8 Stage
        setValue (p, "phS", 4);    // 1/2
        setValue (p, "phF", 0.6f);
        setValue (p, "drt", 1);    // Tube
        setValue (p, "drv", 0.4f);
        setValue (p, "drn", -0.3f);
        auto& flow = ed.getFxFlow();
        flow.refreshForTest();
        ed.refreshForTool();
        check ("FX flow shows the delay with its sync and marks chorus off",
               flow.summary (4).contains ("Stereo") && flow.summary (4).contains ("1/8D") && ! flow.isOn (3) && flow.isOn (4),
               flow.summary (4));
        check ("FX flow shows the EQ gains and the phaser stages and sync",
               flow.isOn (1) && flow.summary (1) == "L +3.0  M -4.5  H +2.0" && flow.isOn (2) && flow.summary (2).startsWith ("8-stage  1/2"),
               flow.summary (1) + " / " + flow.summary (2));
        check ("FX flow shows the drive type and amount", flow.summary (0) == "Tube  40%", flow.summary (0));
        setValue (p, "fxCho", 1);
        setValue (p, "cho", 3);
        setValue (p, "chR", 0.5f);  // ×2
        flow.refreshForTest();
        check ("FX flow shows the chorus mode, rate and mix", flow.isOn (3) && flow.summary (3) == juce::String::fromUTF8 ("I+II  \xc3\x97" "2.00  Mix 50%"), flow.summary (3));
        check ("FX page knobs fit in the page (three compact rows under the flow)",
               ed.getFxFlow().getBottom() < ed.getArpPage().getBottom(), ed.getFxFlow().getBounds().toString());
        ed.refreshForTool();
        shot (ed, "fx");
        for (size_t i = 0; i < before.size(); ++i) p.getParameters()[(int) i]->setValueNotifyingHost (before[i]);
    }
    ed.setLibraryShown (true);
    // Mod のページ: LFO 1・LFO 2・アフタータッチ・Poly Mod。ほかのページとは 1 つだけ
    ed.setModShown (true);
    check ("Mod page opens and closes the Library page", ed.isModShown() && ! ed.isLibraryShown() && p.modShown.load());
    {
        std::vector<float> before;
        for (auto* prm : p.getParameters()) before.push_back (prm->getValue());
        for (auto [id, v] : { std::pair { "lsy", 9.0f }, { "lw", 1.0f }, { "l2w", 4.0f }, { "l2r", 0.4f }, { "l2f", 0.3f }, { "tcs", 2.0f }, { "tcf", 0.35f }, { "tcv", 0.4f }, { "tcl", 0.25f } }) setValue (p, id, v);
        p.touchShown = 0.6f;
        ed.refreshForTool();
        shot (ed, "mod");
        for (size_t i = 0; i < before.size(); ++i) p.getParameters()[(int) i]->setValueNotifyingHost (before[i]);
    }
    ed.setLibraryShown (true);
    check ("Opening Library closes the Mod page", ! ed.isModShown() && ! p.modShown.load());
    // PC キーボード: 2 つの段の全部のキーが鳴り、同じ音の 2 つのキーは両方離すまで鳴り続ける
    {
        auto& kb = ed.getKeyboard();
        juce::String down;
        const auto real = kb.isKeyDown;
        kb.isKeyDown = [&down] (juce::juce_wchar c) { return down.containsChar (c); };
        auto press = [&] (const char* keys) { down = keys; kb.keyStateChanged (true); };
        auto sounding = [&p]
        {
            juce::StringArray s;
            for (int n = 0; n < 128; ++n) if (p.keyboardState.isNoteOn (1, n)) s.add (juce::String (n));
            return s.joinIntoString (",");
        };
        ed.setPcKeyOctave (5);
        juce::String wrong;
        for (auto [row, first] : { std::pair<const char*, int> { "zsxdcvgbhnjm,l.;/", 60 }, { "q2w3er5t6y7ui9o0p", 72 } })
            for (int i = 0; row[i] != 0; ++i)
            {
                const char one[] { row[i], 0 };
                press (one);
                if (sounding() != juce::String (first + i)) wrong << one << "=" << sounding() << " ";
                press ("");
            }
        check ("PC keyboard: every key of both rows plays (Z = C4, Q = C5)", wrong.isEmpty() && sounding().isEmpty(), wrong);
        press (",q"); const bool both = sounding() == "72";
        press ("q");  const bool one = sounding() == "72";
        press ("");
        check ("PC keyboard: a note shared by two keys sounds until both are up", both && one && sounding().isEmpty());
        ed.setMiniKeyboardShown (true);
        press ("z");
        ed.keyPressed (juce::KeyPress (juce::KeyPress::leftKey));
        check ("PC keyboard: Left moves an octave down and stops the held note", p.pcKeyOctave.load() == 4 && sounding().isEmpty(), sounding());
        press (""); press ("z");
        check ("PC keyboard: Z plays C3 after that", sounding() == "48", sounding());
        press ("");
        for (int i = 0; i < 12; ++i) ed.keyPressed (juce::KeyPress (juce::KeyPress::rightKey));
        check ("PC keyboard: the octave stops at the top", p.pcKeyOctave.load() == 8, juce::String (p.pcKeyOctave.load()));
        juce::MemoryBlock state;
        p.getStateInformation (state);
        ed.setPcKeyOctave (5);
        p.setStateInformation (state.getData(), (int) state.getSize());
        ed.refreshForTool();
        check ("PC keyboard: the octave is saved with the project", ed.getKeyboard().getPcOctave() == 8);
        ed.setPcKeyOctave (5);
        check ("PC keyboard: Ctrl+Z is left to Undo", ! kb.keyPressed (juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)) && kb.keyPressed (juce::KeyPress ('z')));
        kb.isKeyDown = real;
    }
    // 言語: 全部のつまみに日英の説明があり、切り替えると画面の文言が変わる
    {
        juce::String missing;
        for (int i = 0; i < pid::arpStep; ++i)
        {
            Lang::set (Lang::Id::ja, false); const auto ja = ParamHelp::description (i);
            Lang::set (Lang::Id::en, false); const auto en = ParamHelp::description (i);
            if (ja.isEmpty() || en.isEmpty() || ja == en) missing << paramDefs()[(size_t) i].name << " ";
        }
        check ("Every knob has help in Japanese and English", missing.isEmpty(), missing);
        const auto tuneTip = ed.getTuneBox().getTooltip();
        Lang::set (Lang::Id::ja, false);
        ed.refreshForTool();
        check ("Switching to Japanese changes the tooltips", ed.getTuneBox().getTooltip() != tuneTip && ed.getTuneBox().getTooltip().contains (juce::String::fromUTF8 ("基準")));
        {
            // 説明の絵（つまみ・選択肢・ボタン）
            juce::Image img (juce::Image::ARGB, 450, 300, true, juce::SoftwareImageType());
            {
            juce::Graphics g (img);
            g.fillAll (juce::Colours::lightgrey);
            int y = 6;
            for (const auto& tip : { ParamHelp::text (pid::fenv), ParamHelp::text (pid::ft), ParamHelp::text (pid::tcf), ed.getTuneBox().getTooltip() })
            {
                const auto b = ed.getLookAndFeel().getTooltipBounds (tip, {}, { 0, 0, 900, 900 });
                juce::Graphics::ScopedSaveState save (g);
                g.setOrigin (10, y);
                ed.getLookAndFeel().drawTooltip (g, tip, b.getWidth(), b.getHeight());
                y += b.getHeight() + 8;
            }
            }
            juce::FileOutputStream os (shotFolder.getChildFile ("ja_tooltips.png"));
            juce::PNGImageFormat().writeImageToStream (img, os);
        }
        ed.setLibraryShown (true); shot (ed, "ja_library");
        ed.getLibrary().showConfirm ("Big Brass"); shot (ed, "ja_confirm"); ed.getLibrary().hideConfirm();
        ed.getLibrary().setOrganizing (true); shot (ed, "ja_organizer"); ed.getLibrary().setOrganizing (false);
        ed.setArpShown (true); shot (ed, "ja_arp");
        ed.setFxShown (true); shot (ed, "ja_fx");
        ed.saveVoiceAs(); shot (ed, "ja_save_as"); ed.getSaveDialog().cancel();
        auto& about = ed.getAboutDialog();
        about.open(); shot (ed, "ja_about");
        Lang::set (Lang::Id::en, false);
        ed.refreshForTool();
        shot (ed, "about");
        check ("About shows the logo and the version", about.hasLogo() && about.versionText().contains (JucePlugin_VersionString), about.versionText());
        ed.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
        check ("Esc closes About, and the tooltips are English again", ! about.isVisible() && ed.getTuneBox().getTooltip() == tuneTip);
        ed.setModShown (true);
    }
    ed.setLibraryShown (true);
    // 基準ピッチ: 選ぶ・打ち込む・読めない字
    {
        auto& box = ed.getTuneBox();
        box.setSelectedId (442, juce::sendNotificationSync);
        const bool chosen = p.getTuning() == 442.0f;
        box.setText ("443.5", juce::sendNotificationSync);
        const bool typed = p.getTuning() == 443.5f && box.getText() == "A = 443.5 Hz";
        box.setText ("abc", juce::sendNotificationSync);
        const bool wrong = p.getTuning() == 443.5f && box.getText() == "A = 443.5 Hz";
        box.setText ("1000", juce::sendNotificationSync);
        const bool limited = p.getTuning() == 480.0f && box.getText() == "A = 480 Hz";
        box.setSelectedId (440, juce::sendNotificationSync);
        check ("Tuning can be chosen and typed; other text changes nothing", chosen && typed && wrong && limited && p.getTuning() == 440.0f, box.getText());
    }
    check ("Opening Library closes the FX page", ! ed.isFxShown() && ! p.fxShown.load());
    ed.setArpShown (true);
    ed.setLibraryShown (true);
    check ("Opening Library closes the Arp page", ! ed.isArpShown() && ! p.arpShown.load());
    check ("Opening Library closes the Scope page and brings the Mini Scope back",
           ed.isLibraryShown() && ! ed.isScopeShown() && ! p.scopeShown.load() && ed.getMiniScope().isVisible());
    ed.setLibraryShown (false);
    ed.setLibraryShown (true);
    auto& lib = ed.getLibrary();
    check ("Opening the page reads the folder", lib.getNumShown() == 8, juce::String (lib.getNumShown()));
    lib.moveSelection (1);
    check ("Selecting a voice loads it", p.getVoiceInfo().name == "Big Brass" && ! lib.isConfirmShowing(), p.getVoiceInfo().name);
    ed.updateVoiceLabel();  // 画面ではタイマーで合わせる
    check ("Voice name label shows the name", ed.getVoiceLabelText().startsWith ("Big Brass") && ed.getStatusText() == "Loaded: Big Brass.df8",
           ed.getVoiceLabelText() + " / " + ed.getStatusText());
    shot (ed, "library");
    setValue (p, "fr", 0.9f);
    lib.moveSelection (1);
    check ("When edited, a confirm bar appears and nothing is loaded yet", lib.isConfirmShowing() && p.getVoiceInfo().name == "Big Brass");
    ed.updateVoiceLabel();
    shot (ed, "library_confirm");
    lib.onConfirmCancel();
    check ("Cancel keeps the edited voice", ! lib.isConfirmShowing() && p.isVoiceModified() && p.getVoiceInfo().name == "Big Brass");

    lib.setSearchText ("glass");
    check ("Search box filters the list", lib.getNumShown() == 1 && lib.getShownName (0) == "Glass Pad");
    lib.setSearchText ({});

    auto& confirm = ed.getConfirmDialog();
    ed.initVoiceWithConfirm();
    check ("Init: asks first", confirm.isVisible() && p.getVoiceInfo().name == "Big Brass");
    confirm.cancel();
    ed.initVoiceWithConfirm();
    confirm.pressDiscard();
    check ("Init: Discard resets", p.getVoiceInfo().name == "Init" && ! p.isVoiceModified());

    const auto bigBrass = root.getChildFile ("Brass/Big Brass.df8");
    ed.openVoiceWithConfirm (bigBrass);
    setValue (p, "fr", 0.66f);
    ed.openVoiceWithConfirm (root.getChildFile ("Pads/Warm Pad.df8"));
    check ("Open: asks first", confirm.isVisible() && p.getVoiceInfo().name == "Big Brass");
    confirm.pressSave();
    check ("Open: Save, then Open saves in place and opens", p.getVoiceInfo().name == "Warm Pad" && ! p.isVoiceModified());
    p.loadVoice (bigBrass, msg);
    check ("The edit was saved to the original file", std::abs (value (p, "fr") - 0.66f) < 1.0e-4f, juce::String (value (p, "fr")));

    // Save As: 同じ名前は 2 回押して上書き
    auto& saveDlg = ed.getSaveDialog();
    ed.saveVoiceAs();
    saveDlg.setNameForTest ("Warm Pad");
    check ("Save As into the same bank: the file is Brass/Warm Pad.df8", saveDlg.targetFile() == root.getChildFile ("Brass/Warm Pad.df8"),
           saveDlg.targetFile().getFullPathName());
    saveDlg.setNameForTest ("Big Brass");
    shot (ed, "save_as");
    saveDlg.pressSave();
    check ("Save As onto an existing file asks once", saveDlg.isVisible() && saveDlg.getWarningText().contains ("Press again"), saveDlg.getWarningText());
    saveDlg.pressSave();
    check ("and overwrites on the second press", ! saveDlg.isVisible() && ! p.isVoiceModified());

    // Factory の音色: 上書き保存は Save As を開いて知らせる
    const auto factoryFile = FactoryVoices::folder().getChildFile ("Factory Test.df8");
    VoiceFile::Info fi;
    fi.name = "Factory Test";
    p.saveVoice (factoryFile, fi, msg);
    const auto factoryText = factoryFile.loadFileAsString();
    setValue (p, "fr", 0.11f);
    ed.saveVoice();
    check ("Save on a Factory voice opens Save As with a warning", saveDlg.isVisible() && saveDlg.getWarningText().contains ("Factory")
                                                                        && factoryFile.loadFileAsString() == factoryText,
           saveDlg.getWarningText());
    ed.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
    check ("Esc closes Save As", ! saveDlg.isVisible());
    FactoryVoices::folder().deleteRecursively();

    // Undo / Redo のキー
    p.loadVoice (bigBrass, msg);
    p.loadVoice (root.getChildFile ("Pads/Warm Pad.df8"), msg);
    ed.keyPressed (juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0));
    check ("Ctrl+Z undoes the load", p.getVoiceInfo().name == "Big Brass", p.getVoiceInfo().name);
    ed.keyPressed (juce::KeyPress ('y', juce::ModifierKeys::commandModifier, 0));
    check ("Ctrl+Y redoes it", p.getVoiceInfo().name == "Warm Pad", p.getVoiceInfo().name);

    // 整理画面: 今の音色を移動するとつなぎ直す、タグの統合
    VoiceLibrary::trashFunction() = [] (const juce::File& f) { return f.deleteFile(); };
    lib.setOrganizing (true);
    auto& org = lib.getOrganizer();
    org.getLeft().setBank ("Pads");
    org.getRight().setBank ("Keys");
    org.getLeft().selectByName ({ "Warm Pad" });
    org.transferSelection (org.getLeft(), true);
    check ("Moving the current voice re-links it", p.getVoiceFile() == root.getChildFile ("Keys/Warm Pad.df8") && ! p.isVoiceModified(),
           p.getVoiceFile().getFullPathName());
    org.getRight().selectByName ({ "Warm Pad", "Clav 1" });
    org.addTagToSelection ("punchy");
    check ("Adding a tag to the selection updates the current voice's tags", p.getVoiceInfo().tags.contains ("Punchy"),
           p.getVoiceInfo().tags.joinIntoString (","));
    shot (ed, "organizer");
    org.renameTag ("Bright", "Warm");
    const auto c = VoiceLibrary::scan (root);
    int bright = 0, warmClav = 0;
    for (const auto& e : c.entries)
    {
        bright += e.info.tags.contains ("Bright") ? 1 : 0;
        if (e.info.name == "Clav 1")
            warmClav = e.info.tags.contains ("Warm") ? 1 : 0;
    }
    check ("Renaming a tag onto an existing one merges it in every file and in tags.json",
           bright == 0 && warmClav == 1 && ! VoiceFile::tagCandidates().contains ("Bright"));
    org.getRight().selectByName ({ "Clav 10" });
    org.askDeleteSelection();
    org.getPrompt().press (0);
    check ("Delete moves the voice to the bin (here: deletes it)", ! root.getChildFile ("Keys/Clav 10.df8").exists());
    check ("Create, rename and delete a bank", org.createBank (org.getLeft(), "New Bank") && org.renameBank (org.getLeft(), "Renamed")
                                                    && root.getChildFile ("Renamed").isDirectory() && org.deleteBank (org.getLeft())
                                                    && ! root.getChildFile ("Renamed").exists());
    lib.setOrganizing (false);

    // Library を閉じると、つまみが戻る
    ed.setLibraryShown (false);
    check ("Closing the Library page hides it", ! ed.isLibraryShown() && ! p.libraryShown.load());
    ed.updateVoiceLabel();
    shot (ed, "synth");
    // いちばん長い字（Saw+Pulse）と、Key を切った Osc B
    setValue (p, "o1w", 3);
    setValue (p, "o2k", 0);
    ed.refreshForTool();
    shot (ed, "synth_fixed_b");
    p.filterBypass = true;
    ed.refreshForTool();
    shot (ed, "synth_bypass");
    p.filterBypass = false;

    p.editorBeingDeleted (editor.get());
    editor.reset();
}
} // namespace

// 本物の processBlock で鳴らして、音の大きさ（左の実効値）を測る
struct LevelMeter
{
    explicit LevelMeter (DF8Processor& proc) : p (proc) { p.prepareToPlay (48000.0, 256); }

    void send (const juce::MidiMessage& m) { pending.addEvent (m, 0); }
    double render (int samples)
    {
        double sumSq = 0.0;
        long counted = 0;
        for (int done = 0; done < samples; done += 256)
        {
            buf.clear();
            juce::MidiBuffer m;
            m.swapWith (pending);
            p.processBlock (buf, m);
            for (int i = 0; i < 256; ++i) { sumSq += buf.getSample (0, i) * buf.getSample (0, i); ++counted; }
        }
        return std::sqrt (sumSq / (double) juce::jmax (1L, counted));
    }

    DF8Processor& p;
    juce::AudioBuffer<float> buf { 2, 256 };
    juce::MidiBuffer pending;
};

// アルペジエーターを切ったあと、鍵盤でじかに弾けるか
void arpOffTest()
{
    std::cout << "\n== Arpeggiator on / off ==\n";
    struct Scenario { const char* name; std::function<void (DF8Processor&, std::function<void (int)>, std::function<void (juce::MidiMessage)>)> run; };
    auto press = [] (int n) { return juce::MidiMessage::noteOn (1, n, (juce::uint8) 100); };
    auto release = [] (int n) { return juce::MidiMessage::noteOff (1, n); };
    const Scenario scenarios[] = {
        { "released, then off", [&] (DF8Processor& p, auto render, auto send)
          { for (int n : { 60, 64, 67 }) send (press (n)); render (24000); for (int n : { 60, 64, 67 }) send (release (n)); render (2000); turn (p, "arpOn", 0); render (4000); } },
        { "off while notes are sounding", [&] (DF8Processor& p, auto render, auto send)
          { for (int n : { 60, 64, 67 }) send (press (n)); render (24100); turn (p, "arpOn", 0); render (100); for (int n : { 60, 64, 67 }) send (release (n)); render (4000); } },
        { "off while keys are held", [&] (DF8Processor& p, auto render, auto send)
          { for (int n : { 60, 64 }) send (press (n)); render (20000); turn (p, "arpOn", 0); render (4000); for (int n : { 60, 64 }) send (release (n)); render (4000); } },
        { "latch, then off", [&] (DF8Processor& p, auto render, auto send)
          { turn (p, "arpLatch", 1); for (int n : { 60, 64 }) send (press (n)); render (6000); for (int n : { 60, 64 }) send (release (n)); render (20000); turn (p, "arpOn", 0); render (4000); } },
        { "tie steps, then off", [&] (DF8Processor& p, auto render, auto send)
          { for (int k = 1; k <= 32; ++k) turn (p, ("arpG" + juce::String (k)).toRawUTF8(), 1.0f);
            for (int n : { 60, 64 }) send (press (n)); render (20000); turn (p, "arpOn", 0); render (100); for (int n : { 60, 64 }) send (release (n)); render (4000); } },
        { "pedal, then off", [&] (DF8Processor& p, auto render, auto send)
          { send (juce::MidiMessage::controllerEvent (1, 64, 127)); send (press (60)); render (3000); send (release (60)); render (20000);
            turn (p, "arpOn", 0); render (4000); send (juce::MidiMessage::controllerEvent (1, 64, 0)); render (4000); } },
        { "mono, then off", [&] (DF8Processor& p, auto render, auto send)
          { turn (p, "vm", 2); for (int n : { 60, 64, 67 }) send (press (n)); render (24100); turn (p, "arpOn", 0); render (100); for (int n : { 60, 64, 67 }) send (release (n)); render (4000); } },
        { "unison, then off", [&] (DF8Processor& p, auto render, auto send)
          { turn (p, "vm", 1); for (int n : { 60, 64, 67 }) send (press (n)); render (24100); turn (p, "arpOn", 0); render (100); for (int n : { 60, 64, 67 }) send (release (n)); render (4000); } },
    };
    for (const auto& sc : scenarios)
    {
        DF8Processor p;
        LevelMeter meter (p);
        auto render = [&] (int samples) { meter.render (samples); };
        auto send = [&] (const juce::MidiMessage& msg) { meter.send (msg); };
        p.initVoice();  // 残響・ディレイなし
        turn (p, "aa", 0.001f);
        turn (p, "ar", 0.01f);
        turn (p, "arpOn", 1);
        sc.run (p, render, send);
        render (24000);  // 鳴り終わるまで
        const double silence = meter.render (4096);
        send (press (72));
        const double rms = meter.render (12000);
        send (release (72));
        render (12000);
        const double after = meter.render (4096);
        check (juce::String ("Arp off (") + sc.name + "): silent before, a key sounds, silent after",
               silence < 0.001 && rms > 0.01 && after < 0.001,
               "before " + juce::String (silence, 5) + ", key " + juce::String (rms, 4) + ", after " + juce::String (after, 5));
    }
}

// 画面の On ボタンで切り替え、画面下の鍵盤（MidiKeyboardState）で弾く。起動したときの音色のまま
void arpOffWithEditorTest()
{
    std::cout << "\n== Arpeggiator on / off from the screen ==\n";
    DF8Processor p;
    LevelMeter meter (p);
    std::unique_ptr<juce::AudioProcessorEditor> editor { p.createEditorAndMakeActive() };
    auto& ed = dynamic_cast<DF8Editor&> (*editor);
    ed.setArpShown (true);
    auto render = [&] (int samples) { return meter.render (samples); };
    auto click = [&] (int note, int holdSamples) { p.keyboardState.noteOn (1, note, 0.8f); const double r = render (holdSamples); p.keyboardState.noteOff (1, note, 0.0f); return r; };
    auto& onButton = ed.getArpPage().getOnButton();

    const double before = click (60, 12000);
    render (48000 * 4);
    for (int round = 1; round <= 3; ++round)
    {
        onButton.setToggleState (true, juce::sendNotificationSync);
        const bool on = p.apvts.getRawParameterValue ("arpOn")->load() > 0.5f;
        const double arpRms = click (60, 24000);
        render (48000 * 4);
        onButton.setToggleState (false, juce::sendNotificationSync);
        const bool off = p.apvts.getRawParameterValue ("arpOn")->load() < 0.5f;
        render (2048);
        const double after = click (64, 12000);
        render (48000 * 4);
        check ("Round " + juce::String (round) + ": On button turns the arp on and off, and the keyboard sounds afterwards",
               on && off && arpRms > 0.01 && after > before * 0.3,
               "on " + juce::String ((int) on) + " off " + juce::String ((int) off) + ", before " + juce::String (before, 4)
                   + ", arp " + juce::String (arpRms, 4) + ", after " + juce::String (after, 4));
    }
    p.editorBeingDeleted (editor.get());
    editor.reset();
}

// DAW から来る「止めて」の合図・バイパス・余韻の長さ
void hostTest()
{
    std::cout << "\n== Panic, MIDI controllers, bypass and tail length ==\n";
    using M = juce::MidiMessage;
    struct Rig
    {
        std::unique_ptr<DF8Processor> owned = std::make_unique<DF8Processor>();  // 大きいのでスタックには置かない
        DF8Processor& p = *owned;
        juce::AudioBuffer<float> buf { 2, 256 };
        juce::MidiBuffer pending;
        bool bypassed = false;
        double level = 0.0;  // 最後の render の大きさ（実効値、dB）
        Rig()
        {
            p.prepareToPlay (48000.0, 256);
            p.initVoice();
            turn (p, "aa", 0.001f);
            turn (p, "ar", 0.05f);
        }
        void send (const M& m) { pending.addEvent (m, 0); }
        double render (double seconds)
        {
            double sum = 0.0;
            const int blocks = juce::jmax (1, juce::roundToInt (seconds * 48000.0 / 256.0));
            for (int b = 0; b < blocks; ++b)
            {
                juce::MidiBuffer m;
                m.swapWith (pending);
                buf.clear();
                if (bypassed) p.processBlockBypassed (buf, m); else p.processBlock (buf, m);
                for (int c = 0; c < 2; ++c) sum += std::pow (buf.getRMSLevel (c, 0, 256), 2.0) / 2.0;
            }
            return level = juce::Decibels::gainToDecibels (std::sqrt (sum / blocks), -200.0);
        }
        int held() const { int n = 0; for (auto& s : p.voiceStates) n += s.load() == 2; return n; }
    };
    auto db = [] (double x) { return juce::String (x, 0) + " dB"; };
    const auto on = [] (int n) { return M::noteOn (1, n, 0.8f); };
    const auto off = [] (int n) { return M::noteOff (1, n); };
    auto wet = [] (DF8Processor& p) { for (auto [id, v] : { std::pair { "dmx", 0.8f }, { "dfb", 0.9f }, { "rvm", 0.8f }, { "rvd", 8.0f } }) turn (p, id, v); };

    {
        // アフタータッチの MIDI: 鍵ごと・チャンネル・アルペジエーターの音・Reset All Controllers
        Rig r;
        turn (r.p, "tcl", 1.0f);
        turn (r.p, "o2l", 0.0f);  // うなりで大きさが揺れないように
        turn (r.p, "drv", 0.0f);
        turn (r.p, "vin", 0.0f);
        turn (r.p, "as", 1.0f);
        r.send (on (60)); r.render (0.3);
        const double rest = r.render (0.5);
        r.send (M::aftertouchChange (1, 60, 127)); r.render (0.2);
        const double key = r.render (0.5) - rest;
        r.send (M::aftertouchChange (1, 60, 0)); r.send (M::channelPressureChange (1, 127)); r.render (0.2);
        const double channel = r.render (0.5) - rest;
        const bool shown = r.p.touchShown.load() == 1.0f;
        r.send (M::controllerEvent (1, 121, 0)); r.render (0.2);
        const double back = r.render (0.5) - rest;
        r.send (off (60)); r.render (0.5);
        turn (r.p, "arpOn", 1.0f); turn (r.p, "arpOct", 1.0f); turn (r.p, "arpLen", 4.0f);
        for (int k = 0; k < 4; ++k) turn (r.p, ("arpG" + juce::String (k + 1)).toRawUTF8(), 1.0f);
        r.send (on (60)); r.render (0.5);
        const double arpRest = r.render (1.0);
        r.send (M::aftertouchChange (1, 60, 127)); r.render (0.5);
        const double arpKey = r.render (1.0) - arpRest;
        auto near12 = [] (double x) { return x > 10.0 && x < 13.0; };
        check ("Aftertouch per key and per channel reaches the sound, also through the arpeggiator",
               near12 (key) && near12 (channel) && near12 (arpKey) && std::abs (back) < 1.0 && shown,
               juce::String (key, 1) + ", " + juce::String (channel, 1) + ", " + juce::String (back, 1) + ", " + juce::String (arpKey, 1) + " dB");
    }
    {
        Rig r;
        wet (r.p);
        r.send (M::controllerEvent (1, 64, 127));
        for (int n : { 48, 55, 60 }) r.send (on (n));
        r.render (1.0);
        r.p.panicWanted = true;  // Panic ボタンと同じ
        r.render (0.1);
        const auto quiet = r.render (0.3);
        r.send (on (64)); r.render (0.2);
        const auto next = r.level;
        r.send (off (64)); r.render (0.1);
        check ("Panic stops hung notes, the pedal and the effect tails; the next note plays normally",
               quiet < -90.0 && next > -40.0 && r.held() == 0, db (quiet) + ", next note " + db (next) + ", " + juce::String (r.held()) + " held");
    }
    {
        Rig r;
        turn (r.p, "arpOn", 1); turn (r.p, "arpLatch", 1);
        for (int n : { 48, 55 }) r.send (on (n));
        r.render (0.5);
        r.p.panicWanted = true;  // 鍵を離した合図が届かないまま
        r.render (0.2);
        const auto quiet = r.render (0.5);
        turn (r.p, "arpOn", 0);
        const auto still = r.render (0.5);
        check ("Panic also forgets the keys of the arpeggiator", quiet < -90.0 && still < -90.0, db (quiet) + ", arp off " + db (still));
    }
    {
        Rig r;
        turn (r.p, "ar", 1.0f);
        r.send (on (60)); r.send (M::controllerEvent (1, 64, 127)); r.send (on (64)); r.render (0.3); r.send (off (64)); r.render (0.1);
        r.send (M::allNotesOff (1)); r.render (0.05);
        const auto tail = r.level;
        const int after = r.held();
        r.send (on (67)); r.render (0.1); r.send (off (67)); r.render (0.1);
        check ("CC 123 lets every note go (the release still sounds, the pedal stays down)", after == 0 && tail > -60.0 && r.held() == 1,
               juce::String (after) + " held, tail " + db (tail) + ", then " + juce::String (r.held()) + " with the pedal");
        r.send (M::allSoundOff (1)); r.render (0.05);
        const auto quiet = r.render (0.1);
        check ("CC 120 stops the sound at once", quiet < -90.0, db (quiet));
        r.send (M::controllerEvent (1, 64, 127)); r.send (on (60)); r.render (0.1); r.send (off (60)); r.render (0.1);
        const int withPedal = r.held();
        r.send (M::allControllersOff (1)); r.render (0.1);
        check ("CC 121 lets go of the pedal", withPedal == 1 && r.held() == 0, juce::String (withPedal) + " -> " + juce::String (r.held()));
    }
    {
        Rig r;
        wet (r.p);
        for (int n : { 48, 55 }) r.send (on (n));
        r.render (0.5);
        r.bypassed = true;
        r.render (0.05);
        const auto silent = r.render (0.2);
        r.send (off (48)); r.send (off (55)); r.render (0.1);
        r.bypassed = false;
        const auto back = r.render (0.5);
        check ("Bypass is silent, and keys let go during it do not hang", silent < -190.0 && back < -90.0 && r.held() == 0, db (silent) + ", back on " + db (back));
        r.bypassed = true; r.render (0.1);
        r.send (on (60)); r.render (0.1);
        r.bypassed = false;
        const auto playing = r.render (0.3);
        r.send (off (60)); r.render (0.2);
        check ("A key held when bypass ends sounds", playing > -40.0 && r.held() == 0, db (playing));
        // 切り替えの所がつながっているか（いちばん鋭い角を、鳴っている音と比べる）
        Rig s;
        for (auto [id, v] : { std::pair { "fc", 250.0f }, { "fenv", 0.0f }, { "as", 1.0f } }) turn (s.p, id, v);
        s.send (on (48)); s.render (0.5);
        std::vector<float> x;
        auto take = [&] (int blocks) { for (int b = 0; b < blocks; ++b) { s.render (0.005); x.insert (x.end(), s.buf.getReadPointer (0), s.buf.getReadPointer (0) + 256); } };
        auto corner = [&] (size_t a, size_t b) { float m = 0; for (size_t i = juce::jmax<size_t> (a, 2); i < b; ++i) m = juce::jmax (m, std::abs (x[i] - 2 * x[i - 1] + x[i - 2])); return m; };
        take (20);
        const auto steady = corner (0, x.size());
        const auto from = x.size();
        s.bypassed = true; take (20);
        const auto jump = juce::Decibels::gainToDecibels (corner (from, x.size()) / steady);
        check ("Bypass fades out without a click", jump < 6.0f, juce::String (jump, 1) + " dB");
    }
    // ホストが処理を止めている間（REAPER で FX のチェックを外したときなど。processBlock は呼ばれず、reset だけが来る）に
    // 離した鍵とペダルは、戻したときに残らない。次の音は鳴る
    for (const bool pedal : { false, true })
    {
        Rig r;
        wet (r.p);
        if (pedal) r.send (M::controllerEvent (1, 64, 127));
        for (int n : { 48, 55 }) r.send (on (n));
        r.send (M::aftertouchChange (1, 48, 127));
        const auto before = r.render (0.5);
        r.p.reset();  // ここで止まり、離した知らせは届かない
        const auto back = r.render (0.5);
        const int hung = r.held();
        const bool touched = r.p.touchShown.load() > 0.0f;
        r.send (on (64));
        const auto next = r.render (0.3);
        r.send (off (64)); r.render (0.1);
        check (juce::String ("Keys let go while the host is stopped do not hang") + (pedal ? ", nor does the pedal" : ""),
               before > -40.0 && back < -90.0 && hung == 0 && ! touched && next > -40.0 && r.held() == 0,
               "before " + db (before) + ", back on " + db (back) + ", " + juce::String (hung) + " held, next note " + db (next) + ", then " + juce::String (r.held()) + " held");
    }
    // アルペジエーター: 押さえていた鍵は離したことになり、Latch の並びは続く（REAPER は再生を始めるときにも reset を呼ぶ）
    for (const bool latch : { false, true })
    {
        Rig r;
        turn (r.p, "arpOn", 1.0f);
        turn (r.p, "arpLatch", latch ? 1.0f : 0.0f);
        r.send (on (60));
        const auto before = r.render (0.5);
        r.p.reset();
        r.render (0.2);
        const auto after = r.render (1.0);
        check (latch ? "The latched arpeggio goes on after the host was stopped" : "The arpeggio of a held key ends when the host is stopped",
               before > -40.0 && (latch ? after > -40.0 : after < -90.0), db (before) + " -> " + db (after));
    }
    {
        // バイパスで休んでいる間に止まったときも残らない
        Rig r;
        r.bypassed = true; r.render (0.1);
        r.send (M::controllerEvent (1, 64, 127)); r.send (on (60)); r.render (0.1);
        r.p.reset();
        r.render (0.1);
        r.bypassed = false;
        const auto back = r.render (0.3);
        check ("Keys pressed during bypass do not hang after the host was stopped", back < -90.0 && r.held() == 0, db (back));
    }
    {
        // 余韻の長さ: 本当に消えるまでより短くないか（書き出しで切れないように）、長すぎないか
        struct Set { const char* id; float value; };
        struct Case { const char* name; std::vector<Set> sets; };
        for (const auto& [name, set] : { Case { "short, dry", { { "rvm", 0 }, { "dmx", 0 } } },
                                         Case { "release 4 s", { { "rvm", 0 }, { "dmx", 0 }, { "ar", 4 }, { "frl", 4 } } },
                                         Case { "delay .4 s x 80%", { { "rvm", 0 }, { "dmx", 0.5f }, { "dt", 0.4f }, { "dfb", 0.8f }, { "dhc", 12000 } } },
                                         Case { "hall 6 s", { { "rvm", 0.6f }, { "rvt", 2 }, { "rvd", 6 }, { "dmx", 0 } } } })
        {
            Rig r;
            turn (r.p, "fc", 6000);
            for (auto [id, v] : set) turn (r.p, id, v);
            r.send (on (60)); const auto loud = r.render (0.5);
            r.send (off (60));
            double t = 0.0;
            while (t < 30.0 && r.render (0.1) > loud - 60.0) t += 0.1;
            const double tail = r.p.getTailLengthSeconds();
            check (juce::String ("Tail length: ") + name, tail >= t && tail < t * 2.5 + 0.5, "says " + juce::String (tail, 1) + " s, -60 dB after " + juce::String (t, 1) + " s");
        }
    }
}

// 時間のかかりそうな処理の目安（合否は見ない）
void timingInfo()
{
    std::cout << "\n== Timing (for information) ==\n";
    auto ms = [] (const char* name, int times, const std::function<void()>& f)
    {
        const auto t = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < times; ++i) f();
        std::cout << "    " << name << ": " << juce::String ((juce::Time::getMillisecondCounterHiRes() - t) / times, 1) << " ms\n";
    };
    ms ("make an instance", 5, [] { const auto made = std::make_unique<DF8Processor>(); });
    const auto owned = std::make_unique<DF8Processor>();
    auto& p = *owned;
    p.prepareToPlay (48000.0, 512);
    // 本物と同じ数の音色を置いた一覧（同梱の音色を書き出した一時フォルダー）
    {
        const auto voices = VoiceFile::folderOverride(), settings = AppSettings::fileOverride();
        VoiceFile::folderOverride() = voices.getSiblingFile ("Timing Voices");
        AppSettings::fileOverride() = voices.getSiblingFile ("Timing settings.json");
        const auto items = FactoryVoices::embedded();
        ms ("write the factory voices for the first time", 1, [&] { FactoryVoices::install (items); });
        ms ("check them at the next start", 3, [&] { FactoryVoices::install (items); });
        size_t found = 0;
        ms ("scan the voice library", 5, [&] { found = VoiceLibrary::scan (VoiceFile::folderOverride()).entries.size(); });
        std::cout << "    (" << (int) found << " voices)\n";
        VoiceFile::folderOverride() = voices;
        AppSettings::fileOverride() = settings;
    }
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    ms ("open the editor", 3, [&]
    {
        if (editor != nullptr) p.editorBeingDeleted (editor.get());
        editor.reset();
        editor.reset (p.createEditorAndMakeActive());
    });
    auto& ed = dynamic_cast<DF8Editor&> (*editor);
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer m;
    m.addEvent (juce::MidiMessage::noteOn (1, 48, 0.9f), 0);
    for (int i = 0; i < 300; ++i) { p.processBlock (buf, m); m.clear(); }
    ms ("paint the main page", 10, [&] { ed.createComponentSnapshot (ed.getLocalBounds()); });
    ed.setScopeShown (true);
    auto& scope = ed.getScopePage();
    for (int i = 0; i < 300; ++i) { p.processBlock (buf, m); if (i % 5 == 0) scope.refreshForTest(); }
    ms ("paint the Scope page, 2D", 10, [&] { scope.createComponentSnapshot (scope.getLocalBounds()); });
    scope.setView3D (true);
    ms ("paint the Scope page, 3D", 10, [&] { scope.createComponentSnapshot (scope.getLocalBounds()); });
    p.editorBeingDeleted (editor.get());
    editor.reset();
}

int main (int argc, char** argv)
{
    std::cout << std::unitbuf;  // 途中で落ちても、そこまでの結果が残るように
    juce::ScopedJuceInitialiser_GUI juceInit;
    Lang::set (Lang::Id::en, false);  // 画面は英語で（OS の言語に左右されないように）
    FactoryVoices::autoInstallEnabled() = false;  // 画面を作っても本物の Voices に書き出さない
    const auto work = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                               : juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("DF8LibraryTest");
    work.deleteRecursively();
    work.createDirectory();
    shotFolder = work;
    VoiceFile::folderOverride() = work.getChildFile ("Voices");
    AppSettings::fileOverride() = work.getChildFile ("settings.json");
    VoiceFile::folderOverride().createDirectory();

    fileFormatTest (VoiceFile::folderOverride());
    stateTest (VoiceFile::folderOverride());
    libraryTest (work.getChildFile ("Library"));
    factoryTest (work.getChildFile ("Factory"));
    editorTest (work.getChildFile ("Editor"));
    arpOffTest();
    arpOffWithEditorTest();
    hostTest();
    timingInfo();

    std::cout << "\n" << (failures == 0 ? "All passed" : juce::String (failures) + " failed") << "\n";
    return failures == 0 ? 0 : 1;
}
