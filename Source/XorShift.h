#pragma once
#include <cstdint>

// 速い乱数（xorshift32）。エンジンのノイズ・ばらつきと、アルペジエーターの Random で使う。s は 0 以外から始める
namespace df8
{
inline uint32_t xorshift32 (uint32_t& s)
{
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}
}
