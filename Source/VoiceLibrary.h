#pragma once

#include "VoiceFile.h"

// 音色フォルダーの中身（Library のページ用。AD-6 の VoiceLibrary.h と同じ形）。
// 音色のフォルダー直下のフォルダー 1 つ = バンク 1 つ。その下の階層の音色も、そのバンクに含める。
// 音色のフォルダーに直接置いた音色は「未分類」（bank = 空文字）
namespace VoiceLibrary
{
struct Entry
{
    juce::File file;
    juce::String bank;  // 空文字 = 未分類
    VoiceFile::Info info;
    juce::Time modified;
};

struct Contents
{
    std::vector<Entry> entries;
    juce::StringArray banks;  // 直下のフォルダー（音色がなくても並べる）
    int unreadable = 0;       // 読めなかった .df8 の数
    bool truncated = false;   // フォルダーが大きすぎて、途中で読むのをやめた
};

// 読む範囲の上限（大きなフォルダーを選んでも画面が固まらないように）
struct Limits
{
    int maxDepth = 4;       // 音色のフォルダーから何段下のフォルダーまで読むか
    int maxFiles = 5000;    // 音色ファイルの数
    int maxFolders = 2000;  // 中を見るフォルダーの数
};

// root からの相対位置で、一番上のフォルダー名（直下なら空文字）
inline juce::String bankOf (const juce::File& file, const juce::File& root)
{
    if (! file.isAChildOf (root))
        return {};
    const auto rel = file.getRelativePathFrom (root).replaceCharacter ('\\', '/');
    return rel.containsChar ('/') ? rel.upToFirstOccurrenceOf ("/", false, false) : juce::String();
}

// バンクの一覧 = 音色のフォルダー直下のフォルダー（隠しフォルダーは除く）
inline juce::StringArray listBanks (const juce::File& root)
{
    juce::StringArray banks;
    if (root.isDirectory())
        for (const auto& dir : root.findChildFiles (juce::File::findDirectories, false))
            if (! dir.isHidden())
                banks.add (dir.getFileName());
    banks.sortNatural();
    return banks;
}

// 音色ファイルに付いているタグのうち、known に無いもの（名前の順）
inline juce::StringArray tagsNotIn (const juce::StringArray& known, const std::vector<Entry>& entries)
{
    juce::StringArray extra;
    for (const auto& e : entries)
        for (const auto& t : e.info.tags)
            if (! known.contains (t))
                extra.addIfNotAlreadyThere (t);
    extra.sortNatural();
    return extra;
}

inline Contents scan (const juce::File& root, const Limits& limits = {})
{
    Contents c;
    if (! root.isDirectory())
        return c;
    c.banks = listBanks (root);

    // 下の階層も読む。ただし深さ・音色の数・フォルダーの数に上限を付け、超えたら途中でやめる
    const auto pattern = juce::String ("*") + VoiceFile::kExtension;
    juce::Array<juce::File> files;
    std::vector<std::pair<juce::File, int>> pending { { root, 0 } };
    int folders = 0;
    while (! pending.empty() && ! c.truncated)
    {
        const auto [dir, depth] = pending.back();
        pending.pop_back();
        for (const auto& f : dir.findChildFiles (juce::File::findFiles, false, pattern))
        {
            if (files.size() >= limits.maxFiles)
            {
                c.truncated = true;
                break;
            }
            files.add (f);
        }
        if (depth >= limits.maxDepth || c.truncated)
            continue;
        for (const auto& sub : dir.findChildFiles (juce::File::findDirectories, false))
        {
            if (sub.isHidden())
                continue;
            if (++folders > limits.maxFolders)
            {
                c.truncated = true;
                break;
            }
            pending.push_back ({ sub, depth + 1 });
        }
    }

    for (const auto& f : files)
    {
        Entry e;
        if (! VoiceFile::readInfo (f, e.info))
        {
            ++c.unreadable;
            continue;
        }
        e.file = f;
        e.bank = bankOf (f, root);
        e.modified = f.getLastModificationTime();
        c.entries.push_back (std::move (e));
    }
    return c;
}

// 絞り込みの条件
struct Filter
{
    bool allBanks = true;
    juce::String bank;            // allBanks = false のとき（空文字 = 未分類）
    juce::String text;            // 名前・メモに含む文字（大文字小文字を区別しない）
    juce::StringArray categories; // どれかに当てはまる
    juce::StringArray tags;       // 全部を含む

    bool matches (const Entry& e) const
    {
        if (! allBanks && e.bank != bank)
            return false;
        if (text.trim().isNotEmpty() && ! e.info.name.containsIgnoreCase (text.trim())
            && ! e.info.comment.containsIgnoreCase (text.trim()))
            return false;
        if (! categories.isEmpty() && ! categories.contains (e.info.category))
            return false;
        for (const auto& t : tags)
            if (! e.info.tags.contains (t))
                return false;
        return true;
    }
};

enum class SortColumn { name = 1, category, tags, bank, modified };

inline void sort (std::vector<const Entry*>& list, SortColumn column, bool forwards)
{
    auto key = [column] (const Entry& e) -> juce::String
    {
        switch (column)
        {
            case SortColumn::category: return e.info.category;
            case SortColumn::tags:     return e.info.tags.joinIntoString (",");
            case SortColumn::bank:     return e.bank;
            default:                   return e.info.name;
        }
    };
    std::stable_sort (list.begin(), list.end(), [&] (const Entry* a, const Entry* b)
    {
        int c = 0;
        if (column == SortColumn::modified)
            c = a->modified < b->modified ? -1 : (b->modified < a->modified ? 1 : 0);
        else
            c = key (*a).compareNatural (key (*b), false);
        if (c != 0)
            return forwards ? c < 0 : c > 0;
        return a->info.name.compareNatural (b->info.name, false) < 0;  // 同じなら名前順（常に昇順）
    });
}

//==============================================================================
// 整理: ファイルの移動・コピー・削除、情報欄の書き換え、バンク（フォルダー）の操作

inline juce::File bankFolder (const juce::String& bank)
{
    return bank.isEmpty() ? VoiceFile::defaultFolder() : VoiceFile::defaultFolder().getChildFile (bank);
}

// 情報欄（名前・カテゴリー・タグなど）だけを書き換える。パラメーターや知らない項目はそのまま
inline bool rewriteInfo (const juce::File& file, const std::function<void (VoiceFile::Info&)>& change, VoiceFile::Info* result = nullptr)
{
    juce::var root;
    if (juce::JSON::parse (file.loadFileAsString(), root).failed() || root.getProperty ("format", "").toString() != VoiceFile::kFormat)
        return false;
    const auto* src = root.getDynamicObject();
    if (src == nullptr)
        return false;
    auto info = VoiceFile::infoFromVar (root);
    if (info.name.isEmpty())
        info.name = file.getFileNameWithoutExtension();
    change (info);

    static const juce::StringArray infoKeys { "name", "category", "tags", "comment", "created", "modified" };
    static const juce::StringArray headKeys { "format", "version", "app" };
    auto* out = new juce::DynamicObject();
    for (const auto& k : headKeys)
        if (src->hasProperty (k))
            out->setProperty (k, src->getProperty (k));
    const auto infoVar = VoiceFile::infoToVar (info);
    for (const auto& p : infoVar.getDynamicObject()->getProperties())
        out->setProperty (p.name, p.value);
    for (const auto& p : src->getProperties())
        if (! headKeys.contains (p.name.toString()) && ! infoKeys.contains (p.name.toString()))
            out->setProperty (p.name, p.value);
    if (! file.replaceWithText (VoiceFile::toText (juce::var (out)), false, false, "\n"))
        return false;
    if (result != nullptr)
        *result = info;
    return true;
}

// 番号を付けた名前（"Brass" → "Brass 2"、"Brass 2" → "Brass 3"）で、dir に空いているファイル
inline juce::File numberedTarget (const juce::File& dir, const juce::String& name, juce::String& newName)
{
    auto base = name.trim();
    int n = 2;
    const auto last = base.fromLastOccurrenceOf (" ", false, false);
    if (base.containsChar (' ') && last.containsOnly ("0123456789") && last.isNotEmpty())
    {
        n = last.getIntValue() + 1;
        base = base.upToLastOccurrenceOf (" ", false, false);
    }
    for (;; ++n)
    {
        newName = base + " " + juce::String (n);
        const auto f = dir.getChildFile (VoiceFile::fileNameFor (newName));
        if (! f.exists())
            return f;
    }
}

// 移動・コピー先のファイル（同じ名前のファイル）
inline juce::File targetFor (const juce::File& src, const juce::File& destDir) { return destDir.getChildFile (src.getFileName()); }

inline bool wouldCollide (const juce::File& src, const juce::File& destDir)
{
    const auto t = targetFor (src, destDir);
    return t.exists() && t != src;
}

struct TransferResult
{
    bool ok = false;
    juce::File from, to;
    VoiceFile::Info info;  // 移動・コピー後の情報欄（番号を付けたら名前も変わる）
};

// destDir の直下へ移動・コピーする。同じ名前があれば、number なら番号を付け、そうでなければ上書きする
inline TransferResult transfer (const juce::File& src, const juce::File& destDir, bool move, bool number)
{
    TransferResult r;
    r.from = src;
    if (! VoiceFile::readInfo (src, r.info))
        return r;
    auto target = targetFor (src, destDir);
    if (target == src)
    {
        if (move)  // 同じ場所への移動は何もしない
        {
            r.ok = true;
            r.to = src;
            return r;
        }
        number = true;  // 同じ場所へのコピーは複製
    }
    juce::String newName = r.info.name;
    if (target.exists() && number)
        target = numberedTarget (destDir, r.info.name, newName);
    if (! destDir.createDirectory())
        return r;
    r.ok = move ? src.moveFileTo (target) : src.copyFileTo (target);
    if (! r.ok)
        return r;
    r.to = target;
    if (newName != r.info.name)
        rewriteInfo (target, [&] (VoiceFile::Info& i) { i.name = newName; }, &r.info);
    return r;
}

// 削除（ごみ箱へ）。確認用ツールでは直接消す
inline std::function<bool (const juce::File&)>& trashFunction()
{
    static std::function<bool (const juce::File&)> f = [] (const juce::File& file) { return file.moveToTrash(); };
    return f;
}

inline bool isLegalBankName (const juce::String& name)
{
    const auto n = name.trim();
    return n.isNotEmpty() && n != "." && n != ".." && juce::File::createLegalFileName (n) == n;
}

// 空のバンク（ファイルもフォルダーもない）だけ消せる
inline bool isBankEmpty (const juce::String& bank)
{
    const auto dir = bankFolder (bank);
    return bank.isNotEmpty() && dir.isDirectory() && dir.findChildFiles (juce::File::findFilesAndDirectories, false).isEmpty();
}
} // namespace VoiceLibrary
