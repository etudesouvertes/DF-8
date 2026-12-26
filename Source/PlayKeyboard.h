#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Params.h"

// 画面下の鍵盤。PC キーボードでも弾ける（並びは AD-6 と同じ）:
//   下の段 Z S X D C V G B H N J M , L . ; /  上の段 Q 2 W 3 E R 5 T 6 Y 7 U I 9 O 0 P（1 オクターブ上）
// 2 つの段は C〜E の 5 つが同じ音になる。JUCE の割り当ては 1 つの音に 1 つのキーしか持てない
// （下の段の , L . ; / が消える）ので、キーの読み取りは自分で行う
class PlayKeyboard final : public juce::MidiKeyboardComponent
{
public:
    static constexpr int kMinOctave = pcKey::kMinOctave, kMaxOctave = pcKey::kMaxOctave, kDefaultOctave = pcKey::kDefaultOctave;

    explicit PlayKeyboard (juce::MidiKeyboardState& s) : MidiKeyboardComponent (s, horizontalKeyboard), notes (s)
    {
        clearKeyMappings();
    }

    std::function<bool (juce::juce_wchar)> isKeyDown = [] (juce::juce_wchar c) { return juce::KeyPress ((int) c).isCurrentlyDown(); };  // テストで差し替える

    // Z のキーで鳴る音のオクターブ。鳴らしている音は止める
    void setPcOctave (int octave)
    {
        octave = juce::jlimit (kMinOctave, kMaxOctave, octave);
        if (octave != pcOctave)
            releasePcKeys();
        pcOctave = octave;
    }
    int getPcOctave() const { return pcOctave; }

    bool keyStateChanged (bool) override
    {
        juce::BigInteger wanted;
        for (const auto* row : { &lowerRow(), &upperRow() })
            for (int i = 0; i < row->length(); ++i)
                if (const int note = 12 * pcOctave + i + (row == &upperRow() ? 12 : 0); note < 128 && isKeyDown ((*row)[i]))
                    wanted.setBit (note);
        if (wanted == held)
            return false;
        const auto before = held;
        held = wanted;
        for (int n = 0; n < 128; ++n)
        {
            if (before[n] && ! wanted[n]) notes.noteOff (getMidiChannel(), n, 0.0f);
            if (wanted[n] && ! before[n]) notes.noteOn (getMidiChannel(), n, 1.0f);
        }
        return true;
    }

    // 弾くキーは受け取ったことにする（DAW のショートカットへ渡さない）
    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key.getModifiers().isAnyModifierKeyDown())
            return false;
        const auto c = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) key.getKeyCode());
        return lowerRow().containsChar (c) || upperRow().containsChar (c);
    }

    void focusLost (FocusChangeType type) override
    {
        releasePcKeys();
        MidiKeyboardComponent::focusLost (type);
    }

private:
    juce::MidiKeyboardState& notes;
    juce::BigInteger held;
    int pcOctave = kDefaultOctave;

    static const juce::String& lowerRow() { static const juce::String s ("zsxdcvgbhnjm,l.;/"); return s; }
    static const juce::String& upperRow() { static const juce::String s ("q2w3er5t6y7ui9o0p"); return s; }

    void releasePcKeys()
    {
        for (int n = 0; n < 128; ++n)
            if (held[n])
                notes.noteOff (getMidiChannel(), n, 0.0f);
        held.clear();
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlayKeyboard)
};
