#pragma once

#include <atomic>
#include <juce_core/juce_core.h>
#include "AppSettings.h"

// 画面の言語（日本語 / 英語）。
//   AD-6 の Lang.h と同じ仕組み。settings.json の "language" が "ja" / "en" ならそれ、無ければ OS の表示言語（日本語なら ja、それ以外は en）。
//   文言は使う場所に日英を並べて書く: Lang::tr ("日本語", "English")
//   切り替えると version() が増える。画面はそれを見て文言を入れ直す（同じ DAW の中の他のインスタンスも）
namespace Lang
{
enum class Id { ja = 0, en = 1 };

namespace detail
{
inline std::atomic<int>& state()
{
    static std::atomic<int> s { -1 };  // -1 = まだ設定を読んでいない
    return s;
}
inline std::atomic<int>& versionCounter()
{
    static std::atomic<int> v { 0 };
    return v;
}
} // namespace detail

inline Id fromSystem()
{
    return juce::SystemStats::getDisplayLanguage().startsWithIgnoreCase ("ja") ? Id::ja : Id::en;
}

inline Id current()
{
    auto& s = detail::state();
    int v = s.load();
    if (v < 0)
    {
        const auto saved = AppSettings::getString ("language");
        v = (int) (saved == "ja" ? Id::ja : (saved == "en" ? Id::en : fromSystem()));
        s = v;
    }
    return (Id) v;
}

inline bool isJapanese() { return current() == Id::ja; }
inline int version() { return detail::versionCounter().load(); }

// save = false なら設定に書かない（確認用ツール）
inline void set (Id id, bool save = true)
{
    if (save)
        AppSettings::setString ("language", id == Id::ja ? "ja" : "en");
    if (detail::state().exchange ((int) id) != (int) id)
        ++detail::versionCounter();
}

inline juce::String tr (const char* ja, const char* en)
{
    return juce::String::fromUTF8 (isJapanese() ? ja : en);  // 英語にも → や – がある
}
} // namespace Lang
