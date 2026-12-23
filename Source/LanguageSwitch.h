#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Lang.h"
#include "UIColours.h"
#include "UIFont.h"

// 画面の言語の切り替え（JA | EN）。AD-6・BZ-16 と同じ形
class LanguageSwitch final : public juce::Component, public juce::SettableTooltipClient
{
public:
    LanguageSwitch()
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus (false);
        setTooltip (juce::String::fromUTF8 ("Language / 表示の言語"));
    }

    void paint (juce::Graphics& g) override
    {
        const bool ja = Lang::isJapanese();
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (col::mod);
        g.fillRoundedRectangle (b, 5.0f);
        g.setColour (col::line);
        g.drawRoundedRectangle (b, 5.0f, 1.0f);
        const auto left = b.withWidth (b.getWidth() * 0.5f), right = b.withTrimmedLeft (b.getWidth() * 0.5f);
        g.setColour (col::ink);
        g.fillRoundedRectangle ((ja ? left : right).reduced (2.0f), 4.0f);
        g.setFont (uiFont (12.0f, juce::Font::bold));
        g.setColour (ja ? juce::Colours::white : col::mute);
        g.drawText ("JA", left, juce::Justification::centred);
        g.setColour (ja ? col::mute : juce::Colours::white);
        g.drawText ("EN", right, juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        Lang::set (e.position.x < (float) getWidth() * 0.5f ? Lang::Id::ja : Lang::Id::en);
        repaint();
    }
};
