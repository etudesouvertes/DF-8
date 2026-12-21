#pragma once

#include <array>
#include <atomic>
#include <cstdint>

// 出力音を画面に渡すためのリングバッファ（オーディオスレッドが書き、画面が読む。ロックなし）
class AudioTap
{
public:
    static constexpr int kSize = 1 << 15;  // 32768 サンプル
    static constexpr int kMask = kSize - 1;

    // オーディオスレッド: L/R の平均（モノラル）を書き込む。right が nullptr ならモノラル
    void push (const float* left, const float* right, int numSamples) noexcept
    {
        auto w = writePos.load (std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
        {
            const float s = right != nullptr ? 0.5f * (left[i] + right[i]) : left[i];
            buffer[(size_t) ((w + i) & kMask)].store (s, std::memory_order_relaxed);
        }
        writePos.store (w + numSamples, std::memory_order_release);
    }

    // 画面: 最新の n サンプルを dest へ。戻り値は最後のサンプルの次の通し番号
    std::int64_t copyLatest (float* dest, int n) const noexcept
    {
        const auto w = writePos.load (std::memory_order_acquire);
        const auto start = w - n;
        for (int i = 0; i < n; ++i)
            dest[i] = start + i >= 0 ? buffer[(size_t) ((start + i) & kMask)].load (std::memory_order_relaxed) : 0.0f;
        return w;
    }

    std::int64_t getWritePos() const noexcept { return writePos.load (std::memory_order_acquire); }

    std::atomic<double> sampleRate { 48000.0 };

private:
    std::array<std::atomic<float>, kSize> buffer {};
    std::atomic<std::int64_t> writePos { 0 };
};
