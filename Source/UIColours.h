#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// DF-8 の色（明るい地に黒、差し色は赤）
namespace col
{
inline const juce::Colour bg (0xffd5dbe0), mod (0xffe7ebee), line (0xffb9c1c7), ink (0xff101214),
    mute (0xff4b545b), red (0xffe8251a), knob (0xff1b1d1f), screen (0xff101417);
}

// 音色のライブラリーの部品（AD-6 から持ってきたもの）が使う名前。中身は DF-8 の色
namespace UIColours
{
inline const juce::Colour& background = col::bg;   // ボタン・入力欄の地
inline const juce::Colour& panel      = col::mod;  // 欄の地
inline const juce::Colour& panelEdge  = col::line; // 枠・選んだ行
inline const juce::Colour& text       = col::ink;
inline const juce::Colour& textDim    = col::mute;
inline const juce::Colour& accent     = col::red;  // オンのボタン・注意
} // namespace UIColours
