#pragma once

#include <juce_core/juce_core.h>

// アプリの設定（音色とは別。%APPDATA%\Etudes ouvertes\DF-8\settings.json、UTF-8 の JSON）
//   知らないキーは残したまま書き換える（AD-6 の AppSettings.h と同じ形）
namespace AppSettings
{
// 確認用ツールで別のファイルを使うとき
inline juce::File& fileOverride()
{
    static juce::File f;
    return f;
}

inline juce::File file()
{
    if (fileOverride() != juce::File())
        return fileOverride();
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Etudes ouvertes").getChildFile ("DF-8").getChildFile ("settings.json");
}

inline juce::var read()
{
    juce::var v;
    const auto f = file();
    if (f.existsAsFile() && juce::JSON::parse (f.loadFileAsString(), v).wasOk() && v.getDynamicObject() != nullptr)
        return v;
    auto* o = new juce::DynamicObject();
    o->setProperty ("format", "DF-8 Settings");
    o->setProperty ("version", 1);
    return juce::var (o);
}

inline juce::String getString (const juce::Identifier& key)
{
    return read().getProperty (key, {}).toString();
}

inline bool setValue (const juce::Identifier& key, const juce::var& value)
{
    auto v = read();
    const auto old = v.getProperty (key, {});
    if (old.isVoid() == value.isVoid() && juce::JSON::toString (old) == juce::JSON::toString (value))  // 配列も中身で比べる
        return true;
    v.getDynamicObject()->setProperty (key, value);
    const auto f = file();
    return f.getParentDirectory().createDirectory()
        && f.replaceWithText (juce::JSON::toString (v, juce::JSON::FormatOptions().withSpacing (juce::JSON::Spacing::multiLine)),
                              false, false, "\n");
}

inline bool setString (const juce::Identifier& key, const juce::String& value)
{
    return setValue (key, value);
}

// 音色のフォルダー（空 = 既定の場所）。よく呼ばれるので、設定ファイルが変わったときだけ読み直す
//   （ほかのプロセス、たとえば Standalone で変えた分も、ファイルの更新時刻で拾う）
inline juce::String voiceFolderPath()
{
    static juce::CriticalSection lock;
    static juce::File cachedFile;
    static juce::Time cachedTime;
    static juce::String cached;
    static bool loaded = false;
    const juce::ScopedLock sl (lock);
    const auto f = file();
    const auto t = f.getLastModificationTime();
    if (! loaded || f != cachedFile || t != cachedTime)
    {
        cached = getString ("voiceFolder");
        cachedFile = f;
        cachedTime = t;
        loaded = true;
    }
    return cached;
}

// 空のファイルで既定に戻す
inline bool setVoiceFolder (const juce::File& dir)
{
    return setString ("voiceFolder", dir == juce::File() ? juce::String() : dir.getFullPathName());
}
} // namespace AppSettings
