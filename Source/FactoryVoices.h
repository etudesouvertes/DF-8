#pragma once

#include "VoiceFile.h"
#include "AppSettings.h"
#if DF8_HAS_FACTORY_VOICES
 #include "FactoryVoicesData.h"
#endif
#include <cstring>
#include <vector>

// 同梱の音色（リポジトリの Voices/Factory/*.df8 をプラグインに埋め込んだもの。AD-6 の FactoryVoices.h と同じ形）
//   起動時に Voices\Factory へ書き出す。Factory は同梱の音色の置き場所で、更新で上書きする:
//   - 音色ごとに、最後に書き出した版の指紋を settings.json の "factoryVoiceVersions" に覚えておく
//   - 同梱の版が変わった音色は、ユーザーが手を加えていても上書きする（直した音色は別のバンクに保存してもらう）
//   - 版が変わっていない音色には触れない。消した音色（ごみ箱に入る）は戻さない
//   - 新しく増えた音色は書き出す
namespace FactoryVoices
{
inline constexpr const char* kBank = "Factory";
inline constexpr const char* kVersionsKey = "factoryVoiceVersions";  // { ファイル名: 指紋 }

struct Item
{
    juce::String fileName;
    const char* data = nullptr;
    int size = 0;
};

inline std::vector<Item> embedded()
{
    std::vector<Item> items;
#if DF8_HAS_FACTORY_VOICES
    for (int i = 0; i < FactoryVoicesData::namedResourceListSize; ++i)
    {
        const char* resource = FactoryVoicesData::namedResourceList[i];
        int size = 0;
        const char* data = FactoryVoicesData::getNamedResource (resource, size);
        const juce::String fileName = juce::String::fromUTF8 (FactoryVoicesData::getNamedResourceOriginalFilename (resource));
        if (data != nullptr && fileName.endsWithIgnoreCase (VoiceFile::kExtension))
            items.push_back ({ fileName, data, size });
    }
#endif
    return items;
}

// 同梱の音色を置くフォルダー（音色のフォルダーを変えても、既定の場所）
inline juce::File folder() { return VoiceFile::standardFolder().getChildFile (kBank); }

// Factory の中のファイルか（保存するときの確認に使う）
inline bool contains (const juce::File& file)
{
    return file != juce::File() && (file == folder() || file.isAChildOf (folder()));
}

// 中身の指紋（64 ビットの FNV-1a を 16 進で）
inline juce::String fingerprint (const void* data, size_t size)
{
    juce::uint64 h = 14695981039346656037ull;
    for (size_t i = 0; i < size; ++i)
    {
        h ^= (juce::uint64) static_cast<const juce::uint8*> (data)[i];
        h *= 1099511628211ull;
    }
    return juce::String::toHexString ((juce::int64) h).paddedLeft ('0', 16);
}

inline bool sameContent (const juce::File& f, const Item& item)
{
    juce::MemoryBlock mb;
    return f.loadFileAsData (mb) && mb.getSize() == (size_t) item.size && std::memcmp (mb.getData(), item.data, (size_t) item.size) == 0;
}

// 書き出した（上書きした）数を返す。書き出せなかった音色は覚えないので、次の起動でもう一度試す
inline int install (const std::vector<Item>& items)
{
    const auto stored = AppSettings::read().getProperty (kVersionsKey, {});
    auto* versions = new juce::DynamicObject();
    if (auto* o = stored.getDynamicObject())
        for (const auto& p : o->getProperties())
            versions->setProperty (p.name, p.value);
    juce::var versionsVar (versions);
    const auto dir = folder();
    int written = 0;
    for (const auto& item : items)
    {
        const auto print = fingerprint (item.data, (size_t) item.size);
        const juce::Identifier key (item.fileName);
        const bool known = versions->hasProperty (key);  // 前に書き出したことがある
        if (versions->getProperty (key).toString() == print)
            continue;  // 版が変わっていない
        const auto f = dir.getChildFile (item.fileName);
        if (known && ! f.existsAsFile())
        {
            versions->setProperty (key, print);  // 消した音色は戻さない
            continue;
        }
        if (! sameContent (f, item))
        {
            if (! dir.createDirectory() || ! f.replaceWithData (item.data, (size_t) item.size))
                continue;
            ++written;
        }
        versions->setProperty (key, print);
    }
    AppSettings::setValue (kVersionsKey, versionsVar);  // 変わっていなければ書かない
    return written;
}

// 確認用ツールでは止める（本物の設定と Voices に書き込まないように）
inline bool& autoInstallEnabled()
{
    static bool enabled = true;
    return enabled;
}

inline int install() { return autoInstallEnabled() ? install (embedded()) : 0; }
} // namespace FactoryVoices
