#pragma once

#include "PluginProcessor.h"
#include "UIColours.h"

// FX のページの上の段: エフェクトのつながり（DRIVE → CHORUS → DELAY → REVERB → OUT）。
// 箱をクリックすると、その段を切る / 入れる（切った段は計算もしない）。箱には今の設定の要約を出す。
// つまみ（DELAY・REVERB・DRIVE・CHORUS）は、ほかの段と同じ作りで画面（DF8Editor）が並べる
class FxFlow final : public juce::Component, private juce::Timer
{
public:
    struct Block { const char* title; int onParam; };
    static constexpr int kBlocks = 4;

    explicit FxFlow (DF8Processor& p) : proc (p)
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
        setRepaintsOnMouseActivity (true);
    }

    static const Block& block (int i)
    {
        static const Block b[kBlocks] { { "DRIVE", pid::fxDrv }, { "CHORUS", pid::fxCho }, { "DELAY", pid::fxDly }, { "REVERB", pid::fxRev } };
        return b[i];
    }

    bool isOn (int i) const { return proc.apvts.getRawParameterValue (paramDefs()[(size_t) block (i).onParam].id)->load() > 0.5f; }

    // 箱に出す要約（2 行目）
    juce::String summary (int i) const
    {
        auto text = [this] (int index) { return param (index)->getCurrentValueAsText(); };
        auto val = [this] (int index) { return proc.apvts.getRawParameterValue (paramDefs()[(size_t) index].id)->load(); };
        switch (i)
        {
            case 0: return val (pid::drv) > 0.001f ? text (pid::drv) : juce::String ("0% (none)");
            case 1: return text (pid::cho);
            case 2: return text (pid::dmd) + "  " + (val (pid::dsy) > 0.5f ? text (pid::dsy) : text (pid::dt)) + "  Mix " + text (pid::dmx);
            default: return text (pid::rvt) + "  " + text (pid::rvd) + "  Mix " + text (pid::rvm);
        }
    }

    juce::Rectangle<int> boxArea (int i) const
    {
        const auto a = content();
        const int gap = 34, outW = 64;
        const int w = (a.getWidth() - outW - gap * kBlocks) / kBlocks;
        return { a.getX() + i * (w + gap), a.getY(), w, a.getHeight() };
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (col::mod);
        g.fillRoundedRectangle (b, 10.0f);
        g.setColour (col::line);
        g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);
        g.setColour (col::mute);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText ("SIGNAL FLOW   (click a box to switch the effect off or on)", 10, 6, getWidth() - 20, 14, juce::Justification::centredLeft);

        const auto mouse = getMouseXYRelative();
        for (int i = 0; i < kBlocks; ++i)
        {
            const auto r = boxArea (i).toFloat();
            const bool on = isOn (i);
            g.setColour (on ? juce::Colours::white : col::bg);
            g.fillRoundedRectangle (r, 8.0f);
            g.setColour (on ? col::ink : col::line);
            g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, isMouseOver() && r.contains (mouse.toFloat()) ? 2.0f : 1.0f);
            // オン / オフの印
            const auto led = juce::Rectangle<float> (r.getX() + 12.0f, r.getY() + 14.0f, 10.0f, 10.0f);
            g.setColour (on ? col::red : col::line);
            g.fillEllipse (led);
            g.setColour (on ? col::ink : col::mute);
            g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
            g.drawText (block (i).title, (int) r.getX() + 30, (int) r.getY() + 8, (int) r.getWidth() - 40, 22, juce::Justification::centredLeft);
            g.setFont (juce::FontOptions (13.0f));
            g.setColour (on ? col::mute : col::mute.withAlpha (0.6f));
            g.drawFittedText (on ? summary (i) : juce::String ("Off"), (int) r.getX() + 12, (int) r.getY() + 36, (int) r.getWidth() - 24, 34,
                              juce::Justification::topLeft, 2, 0.9f);
            // 矢印
            const float ax = r.getRight() + 6.0f, ay = r.getCentreY(), aw = 22.0f;
            g.setColour (col::mute);
            g.drawArrow ({ ax, ay, ax + aw, ay }, 1.6f, 8.0f, 8.0f);
        }
        const auto out = content().withLeft (boxArea (kBlocks - 1).getRight() + 34).toFloat();
        g.setColour (col::ink);
        g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        g.drawText ("OUT", out, juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < kBlocks; ++i)
            if (boxArea (i).contains (e.getPosition()))
            {
                auto* prm = param (block (i).onParam);
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (isOn (i) ? 0.0f : 1.0f);
                prm->endChangeGesture();
                repaint();
            }
    }

    void visibilityChanged() override
    {
        if (isVisible()) { shown.clear(); timerCallback(); startTimerHz (10); }
        else stopTimer();
    }
    void refreshForTest() { timerCallback(); }

private:
    DF8Processor& proc;
    juce::String shown;

    juce::RangedAudioParameter* param (int index) const { return proc.apvts.getParameter (paramDefs()[(size_t) index].id); }
    juce::Rectangle<int> content() const { return getLocalBounds().reduced (14, 0).withTrimmedTop (28).withTrimmedBottom (12); }

    void timerCallback() override
    {
        juce::String now;
        for (int i = 0; i < kBlocks; ++i)
            now << (isOn (i) ? "1" : "0") << summary (i) << "|";
        if (now != shown)
        {
            shown = now;
            repaint();
        }
    }
};
