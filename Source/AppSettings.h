#pragma once

#include <juce_core/juce_core.h>

// アプリの設定（音色とは別。%APPDATA%\Etudes ouvertes\Aether-8\settings.json、UTF-8 の JSON）
//   知らないキーは残したまま書き換える（AD-6 の AppSettings.h と同じ形）
namespace AppSettings
{
inline juce::File file()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Etudes ouvertes").getChildFile ("Aether-8").getChildFile ("settings.json");
}

inline juce::var read()
{
    juce::var v;
    const auto f = file();
    if (f.existsAsFile() && juce::JSON::parse (f.loadFileAsString(), v).wasOk() && v.getDynamicObject() != nullptr)
        return v;
    auto* o = new juce::DynamicObject();
    o->setProperty ("format", "Aether-8 Settings");
    o->setProperty ("version", 1);
    return juce::var (o);
}

inline bool setValue (const juce::Identifier& key, const juce::var& value)
{
    auto v = read();
    const auto old = v.getProperty (key, {});
    if (old.isVoid() == value.isVoid() && juce::JSON::toString (old) == juce::JSON::toString (value))
        return true;
    v.getDynamicObject()->setProperty (key, value);
    const auto f = file();
    return f.getParentDirectory().createDirectory()
        && f.replaceWithText (juce::JSON::toString (v, juce::JSON::FormatOptions().withSpacing (juce::JSON::Spacing::multiLine)),
                              false, false, "\n");
}
} // namespace AppSettings
