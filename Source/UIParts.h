#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "UIColours.h"
#include "UIFont.h"

// 画面の部品の見た目と決まりごと（いろいろな画面で同じものを使う）
namespace UIParts
{
// 角の丸い欄。地を塗って、1 px の枠を付ける
inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, float corner = 10.0f, juce::Colour edge = UIColours::panelEdge)
{
    g.setColour (UIColours::panel);
    g.fillRoundedRectangle (r, corner);
    g.setColour (edge);
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

// 重ねて出す画面（確認・保存・About）: 後ろを暗くして、箱を置く
inline void drawDialog (juce::Graphics& g, juce::Rectangle<int> box)
{
    g.fillAll (juce::Colours::black.withAlpha (0.35f));
    drawPanel (g, box.toFloat(), 8.0f);
}

// ふつうのボタン（クリックしても、キー入力は鍵盤に残す）
inline void styleButton (juce::TextButton& b)
{
    b.setColour (juce::TextButton::buttonColourId, UIColours::background);
    b.setWantsKeyboardFocus (false);
}

// オンのときの色（字は白）
inline void styleOnColour (juce::TextButton& b, juce::Colour on)
{
    b.setColour (juce::TextButton::buttonOnColourId, on);
    b.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
}

// 押すたびにオン / オフが替わるボタン（カテゴリー・タグ）
inline std::unique_ptr<juce::TextButton> makeToggle (const juce::String& name, juce::Component& parent)
{
    auto b = std::make_unique<juce::TextButton> (name);
    b->setClickingTogglesState (true);
    styleButton (*b);
    styleOnColour (*b, UIColours::accent);
    b->setColour (juce::TextButton::textColourOffId, UIColours::text);
    parent.addAndMakeVisible (*b);
    return b;
}

// 字の入力欄
inline void styleEditor (juce::TextEditor& e, float height = 13.0f)
{
    e.setColour (juce::TextEditor::backgroundColourId, juce::Colours::white);
    e.setColour (juce::TextEditor::textColourId, UIColours::text);
    e.setColour (juce::TextEditor::outlineColourId, UIColours::panelEdge);
    e.setFont (uiFont (height));
}

// 回すつまみ（上下のドラッグ。Shift で細かく。値は下に）
inline void styleKnob (juce::Slider& s)
{
    s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    s.setMouseDragSensitivity (180);
    s.setVelocityModeParameters (0.6, 1, 0.08, true, juce::ModifierKeys::shiftModifier);
}

// ボタンやメニューをクリックしても、キー入力は鍵盤（PC キーボードで弾く）に残す。
// JUCE は、クリックした部品がキー入力を受けないと、同じ画面の中で受けられる部品（つまみの値の欄など）を探して渡すため
inline std::unique_ptr<juce::ComponentTraverser> makeNoDefaultTraverser()
{
    struct NoDefault final : juce::KeyboardFocusTraverser
    {
        juce::Component* getDefaultComponent (juce::Component*) override { return nullptr; }
    };
    return std::make_unique<NoDefault>();
}
} // namespace UIParts
