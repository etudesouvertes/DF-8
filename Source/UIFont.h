#pragma once

#include <juce_graphics/juce_graphics.h>
#include "Lang.h"

// 画面の文字。日本語の字は Meiryo で出す（指定しないと、かなの細い Yu Gothic UI になり、小さい字では読みにくい）
inline juce::FontOptions uiFont (float height, int style = juce::Font::plain)
{
    return juce::FontOptions (height, style).withFallbacks ({ "Meiryo", "Yu Gothic UI" });
}

// 文（説明・知らせ・確認）。日本語では、英字も Meiryo にして大きさをそろえる（Meiryo は行の高さが大きいので、その分も足す）
inline juce::FontOptions sentenceFont (float height, int style = juce::Font::plain)
{
    if (Lang::isJapanese())
        return juce::FontOptions ("Meiryo", height * 1.35f, style).withFallbacks ({ "Yu Gothic UI" });
    return uiFont (height, style);
}
