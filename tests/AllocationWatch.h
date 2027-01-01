// 音声処理の中でのメモリの確保と解放を数える（DF8RealtimeTest で使う）。
// malloc・new・realloc・free は、どれも最後に HeapAlloc / HeapReAlloc / HeapFree を呼ぶ。この実行ファイルから
// それらへの呼び出しを差し替えて数える（JUCE の HeapBlock は malloc を使うので、operator new を見るだけでは足りない）。
// Windows の DLL の中で起きる確保は数えない。
// macOS では、malloc や operator new と同じ名前の関数をこの実行ファイルに置いて数える（OS のライブラリーの中で起きる確保は、同じく数えない）。
#pragma once
#include <array>
#include <string>
#include <vector>

namespace AllocationWatch
{
struct Record
{
    static constexpr int kFrames = 24, kSites = 16;
    struct Site { std::array<void*, kFrames> frames {}; int depth = 0; unsigned long hash = 0; int count = 0; };
    int allocations = 0, frees = 0, numSites = 0;
    std::array<Site, kSites> sites;  // 呼び出し元ごと（数えている間にメモリを確保しないよう、固定の大きさ）
};

bool install();  // main の始めのほうで 1 回。差し替えられなければ false

// 作ったスレッドの、このスコープの中だけを数える
class Scope
{
public:
    explicit Scope (Record&) noexcept;
    ~Scope();
    Scope (const Scope&) = delete;
    Scope& operator= (const Scope&) = delete;
};

std::vector<std::string> describe (const Record&);  // 呼び出し元の関数の名前（PDB があるとき）
void pumpMessages();                                // たまっているウィンドウメッセージを処理する
}
