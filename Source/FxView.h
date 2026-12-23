#pragma once

#include "PluginProcessor.h"
#include "UIColours.h"
#include "UIFont.h"
#include "ParamHelp.h"

// FX のページの上の帯: エフェクトのつながり（DRIVE → EQ → PHASER → CHORUS → DELAY → REVERB → OUT）。
// 箱をクリックすると、その段を切る / 入れる（切った段は計算もしない）。箱には今の設定の要約を出す。
// つまみは、ほかの段と同じ作りで画面（DF8Editor）が並べる（つながりの順に、左から右・上から下）
class FxFlow final : public juce::Component, public juce::TooltipClient, private juce::Timer
{
public:
    struct Block { const char* title; int onParam; };
    static constexpr int kBlocks = 6;

    explicit FxFlow (DF8Processor& p) : proc (p)
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
        setRepaintsOnMouseActivity (true);
    }

    static const Block& block (int i)
    {
        static const Block b[kBlocks] { { "DRIVE", pid::fxDrv }, { "EQ", pid::fxEq }, { "PHASER", pid::fxPha },
                                        { "CHORUS", pid::fxCho }, { "DELAY", pid::fxDly }, { "REVERB", pid::fxRev } };
        return b[i];
    }

    bool isOn (int i) const { return proc.apvts.getRawParameterValue (paramDefs()[(size_t) block (i).onParam].id)->load() > 0.5f; }

    // 箱に出す要約（2 行目）
    juce::String summary (int i) const
    {
        auto text = [this] (int index) { return param (index)->getCurrentValueAsText(); };
        auto val = [this] (int index) { return proc.apvts.getRawParameterValue (paramDefs()[(size_t) index].id)->load(); };
        auto db = [&val] (int index) { const float v = val (index); return std::abs (v) < 0.05f ? juce::String ("0") : (v > 0 ? "+" : "") + juce::String (v, 1); };
        switch (i)
        {
            case 0: return val (pid::drv) > 0.001f ? text (pid::drt) + "  " + text (pid::drv) : juce::String ("0% (none)");
            case 1: return "L " + db (pid::eqLo) + "  M " + db (pid::eqMid) + "  H " + db (pid::eqHi);
            case 2: return text (pid::phSt).upToFirstOccurrenceOf (" ", false, false) + "-stage  "
                           + (val (pid::phS) > 0.5f ? text (pid::phS) : text (pid::phR)) + "  Mix " + text (pid::phM);
            case 3: return val (pid::cho) > 0.5f ? text (pid::cho) + "  " + text (pid::chR) + "  Mix " + text (pid::chM) : text (pid::cho);
            case 4: return text (pid::dmd) + "  " + (val (pid::dsy) > 0.5f ? text (pid::dsy) : text (pid::dt)) + "  Mix " + text (pid::dmx);
            default: return text (pid::rvt) + "  " + text (pid::rvd) + "  Mix " + text (pid::rvm);
        }
    }

    juce::Rectangle<int> boxArea (int i) const
    {
        const auto a = content();
        const int gap = 26, outW = 44;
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
        g.setFont (uiFont (12.0f, juce::Font::bold));
        g.drawText ("SIGNAL FLOW", 10, 6, 200, 14, juce::Justification::centredLeft);
        g.setFont (sentenceFont (12.0f));
        g.drawText (Lang::tr ("箱をクリックすると、そのエフェクトを切る・入れる", "Click a box to switch the effect off or on"), 10, 6, getWidth() - 24, 14, juce::Justification::centredRight);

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
            const auto led = juce::Rectangle<float> (r.getX() + 9.0f, r.getY() + 8.0f, 8.0f, 8.0f);
            g.setColour (on ? col::red : col::line);
            g.fillEllipse (led);
            g.setColour (on ? col::ink : col::mute);
            g.setFont (uiFont (13.5f, juce::Font::bold));
            g.drawText (block (i).title, (int) r.getX() + 22, (int) r.getY() + 3, (int) r.getWidth() - 28, 18, juce::Justification::centredLeft);
            g.setFont (uiFont (12.0f));
            g.setColour (on ? col::mute : col::mute.withAlpha (0.6f));
            g.drawFittedText (on ? summary (i) : juce::String ("Off"), (int) r.getX() + 9, (int) r.getY() + 21, (int) r.getWidth() - 14, 16,
                              juce::Justification::centredLeft, 1, 0.85f);
            // 矢印
            const float ax = r.getRight() + 4.0f, ay = r.getCentreY(), aw = 18.0f;
            g.setColour (col::mute);
            g.drawArrow ({ ax, ay, ax + aw, ay }, 1.6f, 8.0f, 8.0f);
        }
        const auto out = content().withLeft (boxArea (kBlocks - 1).getRight() + 26).toFloat();
        g.setColour (col::ink);
        g.setFont (uiFont (13.5f, juce::Font::bold));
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

    juce::String getTooltip() override
    {
        for (int i = 0; i < kBlocks; ++i)
            if (boxArea (i).contains (getMouseXYRelative()))
                return ParamHelp::text (block (i).onParam);
        return {};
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
    juce::Rectangle<int> content() const { return getLocalBounds().reduced (10, 0).withTrimmedTop (24).withTrimmedBottom (8); }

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
