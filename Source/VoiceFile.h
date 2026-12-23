#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "AppSettings.h"
#include "Lang.h"
#include <functional>
#include <utility>
#include <vector>

// DF-8 の音色ファイル（.df8）。中身は UTF-8 の JSON（AD-6 の .hfm と同じ形）。
// パラメーターは ID 名と値（つまみに出る単位）の組で書くので、パラメーターが増えても古いファイルを読める。
//   足りない値 → 初期値、知らない ID → 無視、範囲外 → 範囲内に収める
// パラメーターは全部が音色に入る（AD-6 と違い、演奏環境の設定はない）
namespace VoiceFile
{
inline constexpr const char* kFormat = "DF-8 Voice";
inline constexpr int kVersion = 1;
inline constexpr const char* kExtension = ".df8";

// カテゴリーの候補（1 つだけ選ぶ。AD-6 と同じ）
inline const juce::StringArray& categories()
{
    static const juce::StringArray c { "Brass", "Strings", "Woodwind", "Pad", "Keys", "E.Piano", "Organ", "Bass",
                                       "Lead", "Bell", "Mallet", "Pluck", "Percussion", "FX", "Other" };
    return c;
}

// 標準のタグ（AD-6 と同じ英語の名前）。tags.json がないときの候補
inline const juce::StringArray& standardTags()
{
    static const juce::StringArray t { "Bright", "Dark", "Soft", "Hard", "Fat", "Thin", "Metallic", "Warm", "Punchy",
                                       "Slow Attack", "Long Tail", "Evolving", "Mono", "Unison", "Arp", "WIP" };
    return t;
}

// 入力やファイルの文字 → 内部の名前（標準のタグなら大文字小文字の違いを吸収して標準の書き方に）
inline juce::String tagKey (const juce::String& s)
{
    const auto t = s.trim();
    for (const auto& s2 : standardTags())
        if (t.equalsIgnoreCase (s2))
            return s2;
    return t;
}

// あとから足したパラメーター。古いファイルに無いのは当たり前なので、足りない値として数えない（初期値で読む）。
// パラメーターを増やしたら、ここに足す
inline bool isAddedLater (const juce::String& paramId)
{
    static const juce::StringArray later {
        "ring",                 // リングモジュレーター（Osc A × Osc B）
        "rvt", "rvd", "rvm",    // リバーブ
        "ldl", "la",            // LFO のディレイ、LFO → 音量（トレモロ）
        "hpf",                  // ハイパスフィルター
        "dmd", "dsy", "dhc", "dlc", "dwo",       // ディレイの Mode・Sync・Hi Cut・Lo Cut・Wow
        "rvp", "rvn", "rvl",                     // リバーブの Pre-delay・Tone・Lo Cut
        "fxDrv", "fxCho", "fxDly", "fxRev",      // エフェクトの段ごとのオン / オフ
        "eqLo", "eqMid", "eqMf", "eqHi", "fxEq", // EQ
        "phSt", "phS", "phR", "phD", "phF", "phM", "fxPha",  // フェイザー
        "drt", "drn", "chR", "chD", "chM",       // ドライブの Type・Tone、コーラスの Rate・Depth・Mix
        "o2k", "o2hz",                           // Osc B の Key・Freq
        "lsy", "l2w", "l2s", "l2r", "l2p", "l2f", "l2pw", "l2a",  // LFO の Sync、LFO 2
        "tcs", "tcf", "tcv", "tcl", "stk",       // アフタータッチ、Poly の Stack
    };
    return later.contains (paramId)
        || paramId.startsWith ("arp");  // アルペジエーター
}

// 確認用ツールで別のフォルダーを使うとき
inline juce::File& folderOverride()
{
    static juce::File f;
    return f;
}

// 既定の場所（同梱の音色 Factory はいつもここに書き出す）
inline juce::File standardFolder()
{
    if (folderOverride() != juce::File())
        return folderOverride();
    // ドキュメントが OneDrive に移されていても、ホームフォルダー直下の Documents に置く（AD-6 と同じ）
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Documents")
        .getChildFile ("Etudes ouvertes").getChildFile ("DF-8").getChildFile ("Voices");
}

// Library で選んだフォルダー（選んでいなければ空）
inline juce::File chosenFolder()
{
    const auto path = AppSettings::voiceFolderPath();
    return juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
}

// 今使う音色のフォルダー。選んだフォルダーが見つからない（外付けのドライブを外したなど）ときは既定の場所
inline juce::File defaultFolder()
{
    if (folderOverride() != juce::File())
        return folderOverride();
    const auto chosen = chosenFolder();
    return chosen != juce::File() && chosen.isDirectory() ? chosen : standardFolder();
}

inline juce::String toText (const juce::var& v)
{
    return juce::JSON::toString (v, juce::JSON::FormatOptions().withSpacing (juce::JSON::Spacing::multiLine).withMaxDecimalPlaces (6));
}

// タグの候補（音色のフォルダーの tags.json。ライブラリーと一緒に持ち運べるように）
inline juce::File tagFile() { return defaultFolder().getChildFile ("tags.json"); }

inline juce::StringArray tagCandidates()
{
    juce::var v;
    const auto f = tagFile();
    if (f.existsAsFile() && juce::JSON::parse (f.loadFileAsString(), v).wasOk())
        if (const auto* a = v.getProperty ("tags", {}).getArray())
        {
            juce::StringArray t;
            for (const auto& s : *a)
                if (s.toString().trim().isNotEmpty())
                    t.addIfNotAlreadyThere (tagKey (s.toString()));
            return t;
        }
    return standardTags();
}

inline bool saveTagCandidates (const juce::StringArray& tags)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("format", "DF-8 Tags");
    o->setProperty ("version", 1);
    juce::Array<juce::var> a;
    for (const auto& t : tags)
        a.add (t);
    o->setProperty ("tags", a);
    return defaultFolder().createDirectory() && tagFile().replaceWithText (toText (juce::var (o)), false, false, "\n");
}

// 音色名からファイル名を作る（使えない文字は置き換え）
inline juce::String fileNameFor (const juce::String& voiceName)
{
    auto n = juce::File::createLegalFileName (voiceName.trim()).trim();
    return (n.isEmpty() ? juce::String ("Untitled") : n) + kExtension;
}

struct Info
{
    juce::String name { "Init" }, category, comment;
    juce::StringArray tags;
    juce::String created, modified;  // ISO 8601
};

inline juce::var infoToVar (const Info& info)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("name", info.name);
    o->setProperty ("category", info.category);
    juce::Array<juce::var> tags;
    for (const auto& t : info.tags)
        tags.add (t);
    o->setProperty ("tags", tags);
    o->setProperty ("comment", info.comment);
    if (info.created.isNotEmpty())
        o->setProperty ("created", info.created);
    if (info.modified.isNotEmpty())
        o->setProperty ("modified", info.modified);
    return juce::var (o);
}

inline Info infoFromVar (const juce::var& v)
{
    Info info;
    info.name = v.getProperty ("name", "").toString();
    info.category = v.getProperty ("category", "").toString();
    if (! categories().contains (info.category))
        info.category = {};
    if (const auto* tags = v.getProperty ("tags", {}).getArray())
        for (const auto& t : *tags)
            if (t.toString().trim().isNotEmpty())
                info.tags.addIfNotAlreadyThere (tagKey (t.toString()));
    info.comment = v.getProperty ("comment", "").toString();
    info.created = v.getProperty ("created", "").toString();
    info.modified = v.getProperty ("modified", "").toString();
    return info;
}

// ファイルの情報欄だけを読む（ライブラリーの一覧用）
inline bool readInfo (const juce::File& file, Info& info)
{
    juce::var root;
    if (juce::JSON::parse (file.loadFileAsString(), root).failed() || root.getProperty ("format", "").toString() != kFormat)
        return false;
    info = infoFromVar (root);
    if (info.name.isEmpty())
        info.name = file.getFileNameWithoutExtension();
    return true;
}

// パラメーター 1 つの値を JSON の値に（選択式は表示名、オン/オフは true/false、整数は整数）
// normalised = 0〜1 の値（今の値でなくてもよい）
inline juce::var paramValueToVar (juce::RangedAudioParameter& p, float normalised)
{
    const float v = p.convertFrom0to1 (normalised);
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (&p))
        return c->choices[juce::jlimit (0, c->choices.size() - 1, juce::roundToInt (v))];
    if (dynamic_cast<juce::AudioParameterBool*> (&p) != nullptr)
        return normalised >= 0.5f;
    if (dynamic_cast<juce::AudioParameterInt*> (&p) != nullptr)
        return juce::roundToInt (v);
    // つまみの刻み（1 など）の桁で書く（刻みがなければ小数 6 桁まで）
    const auto& range = p.getNormalisableRange();
    const int decimals = range.interval > 0.0f ? juce::jlimit (0, 6, (int) std::ceil (-std::log10 (range.interval) - 1.0e-6)) : 6;
    return juce::String (v, decimals).getDoubleValue();
}

inline juce::var paramToVar (juce::RangedAudioParameter& p) { return paramValueToVar (p, p.getValue()); }

// JSON の値をパラメーターの 0〜1 の値に。読めなければ false
inline bool varToNormalised (juce::RangedAudioParameter& p, const juce::var& v, float& normalised)
{
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (&p))
    {
        int index = -1;
        if (v.isString())
            index = c->choices.indexOf (v.toString(), true);
        else if (v.isInt() || v.isInt64() || v.isDouble())
            index = (int) v;
        if (! juce::isPositiveAndBelow (index, c->choices.size()))
            return false;
        normalised = c->convertTo0to1 ((float) index);
        return true;
    }
    if (dynamic_cast<juce::AudioParameterBool*> (&p) != nullptr)
    {
        if (! (v.isBool() || v.isInt() || v.isInt64() || v.isDouble()))
            return false;
        normalised = (bool) v ? 1.0f : 0.0f;
        return true;
    }
    if (! (v.isInt() || v.isInt64() || v.isDouble()))
        return false;
    const auto& range = p.getNormalisableRange();
    normalised = p.convertTo0to1 (juce::jlimit (range.start, range.end, (float) (double) v));
    return true;
}

inline juce::String toJson (juce::AudioProcessor& proc, const Info& info, const juce::String& appVersion)
{
    auto* root = new juce::DynamicObject();
    root->setProperty ("format", kFormat);
    root->setProperty ("version", kVersion);
    root->setProperty ("app", "DF-8 " + appVersion);
    const auto infoVar = infoToVar (info);
    if (auto* infoObj = infoVar.getDynamicObject())
        for (const auto& prop : infoObj->getProperties())
            root->setProperty (prop.name, prop.value);

    auto* params = new juce::DynamicObject();
    for (auto* p : proc.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            params->setProperty (rp->getParameterID(), paramToVar (*rp));
    root->setProperty ("params", juce::var (params));

    return toText (juce::var (root));
}

// 読み込んだ値（すぐには反映しない。全部読めてから反映する）
struct Parsed
{
    Info info;
    std::vector<std::pair<juce::RangedAudioParameter*, float>> values;  // 0〜1 の値
    int missing = 0, unknown = 0, invalid = 0;
    bool newerVersion = false;
};

inline bool parse (const juce::String& text, juce::AudioProcessor& proc, Parsed& out, juce::String& error)
{
    juce::var root;
    if (const auto r = juce::JSON::parse (text, root); r.failed() || ! root.isObject())
    {
        error = Lang::tr ("JSON として読めません", "Not readable as JSON");
        return false;
    }
    if (root.getProperty ("format", "").toString() != kFormat)
    {
        error = Lang::tr ("DF-8 の音色ファイルではありません", "Not a DF-8 voice file");
        return false;
    }
    out.newerVersion = (int) root.getProperty ("version", 0) > kVersion;
    out.info = infoFromVar (root);

    const auto params = root.getProperty ("params", {});
    auto* obj = params.getDynamicObject();
    if (obj == nullptr)
    {
        error = Lang::tr ("つまみの値がありません", "No parameters");
        return false;
    }

    juce::StringArray known;
    for (auto* p : proc.getParameters())
    {
        auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p);
        if (rp == nullptr)
            continue;
        const auto& paramId = rp->getParameterID();
        known.add (paramId);
        float v = rp->getDefaultValue();
        if (! obj->hasProperty (paramId))
        {
            if (! isAddedLater (paramId))  // あとから足した値は、無くても知らせない
                ++out.missing;
        }
        else if (! varToNormalised (*rp, obj->getProperty (paramId), v))
        {
            ++out.invalid;
            v = rp->getDefaultValue();
        }
        out.values.push_back ({ rp, v });
    }
    for (const auto& prop : obj->getProperties())
        if (! known.contains (prop.name.toString()))
            ++out.unknown;
    return true;
}
} // namespace VoiceFile
