#pragma once

#include "PluginProcessor.h"
#include "UIColours.h"
#include "UIFont.h"
#include "ParamHelp.h"
#include <set>

// Arp のページ: 上の行に全体の設定、下に 32 拍の並び（VEL・GATE・OCT・STEP の 4 段）。
// Library のページと同じ場所（つまみの上の 3 段）に開き、下の段と鍵盤はそのまま使える。
//   並びはマウスでなぞって描く（1 回のドラッグが元に戻す 1 回分）。ダブルクリックで初期値。番号をクリックで、そこまでの長さに
class ArpStepGrid final : public juce::Component
{
public:
    explicit ArpStepGrid (DF8Processor& p) : proc (p)
    {
        const auto& defs = paramDefs();
        for (int lane = 0; lane < pid::kArpLanes; ++lane)
            for (int k = 0; k < pid::kArpSteps; ++k)
                params[lane][k] = proc.apvts.getParameter (defs[(size_t) pid::arpStepId (lane, k)].id);
        lengthParam = proc.apvts.getParameter (defs[(size_t) pid::arpLen].id);
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
    }

    static constexpr int kLabelW = 52, kNumH = 18;

    // 段の場所（この部品の中の座標）
    juce::Rectangle<int> laneArea (int lane) const
    {
        const int x = kLabelW, w = getWidth() - kLabelW;
        switch (lane)
        {
            case pid::laneVel:  return { x, kNumH + 2, w, 84 };
            case pid::laneGate: return { x, kNumH + 92, w, 58 };
            case pid::laneOct:  return { x, kNumH + 156, w, 40 };
            default:            return { x, kNumH + 202, w, 24 };
        }
    }
    float stepWidth() const { return (float) (getWidth() - kLabelW) / (float) pid::kArpSteps; }
    int stepAt (int x) const { return juce::jlimit (0, pid::kArpSteps - 1, (int) std::floor ((float) (x - kLabelW) / stepWidth())); }
    juce::Rectangle<float> cell (int lane, int k) const
    {
        const auto a = laneArea (lane).toFloat();
        const float w = stepWidth();
        return { a.getX() + w * (float) k, a.getY(), w, a.getHeight() };
    }

    int length() const { return juce::roundToInt (lengthParam->convertFrom0to1 (lengthParam->getValue())); }
    float value (int lane, int k) const { return params[lane][k]->getValue(); }  // 0〜1

    void paint (juce::Graphics& g) override
    {
        const int len = length();
        const int playing = proc.arpStepShown.load (std::memory_order_relaxed);
        const float w = stepWidth();
        static const char* names[] { "VEL", "GATE", "OCT", "STEP" };

        // 段の地と名前
        for (int lane = 0; lane < pid::kArpLanes; ++lane)
        {
            const auto a = laneArea (lane);
            g.setColour (juce::Colours::white);
            g.fillRect (a);
            g.setColour (col::mute);
            g.setFont (uiFont (12.0f, juce::Font::bold));
            g.drawText (names[lane], 0, a.getY(), kLabelW - 8, a.getHeight(), juce::Justification::centredRight);
        }
        // 長さより後ろの拍は暗く
        if (len < pid::kArpSteps)
        {
            const float x = (float) kLabelW + w * (float) len;
            g.setColour (col::bg.withAlpha (0.7f));
            for (int lane = 0; lane < pid::kArpLanes; ++lane)
            {
                const auto a = laneArea (lane).toFloat();
                g.fillRect (a.withLeft (x));
            }
        }
        // 今の拍
        if (juce::isPositiveAndBelow (playing, pid::kArpSteps))
        {
            g.setColour (col::red.withAlpha (0.12f));
            g.fillRect (juce::Rectangle<float> ((float) kLabelW + w * (float) playing, (float) kNumH, w, (float) (laneArea (pid::lanePlay).getBottom() - kNumH)));
        }

        // 拍の番号（長さの内側は黒、今の拍は赤）
        g.setFont (uiFont (11.5f, juce::Font::bold));
        for (int k = 0; k < pid::kArpSteps; ++k)
        {
            g.setColour (k == playing ? col::red : k < len ? col::ink : col::mute.withAlpha (0.6f));
            g.drawText (juce::String (k + 1), juce::Rectangle<float> ((float) kLabelW + w * (float) k, 0.0f, w, (float) kNumH), juce::Justification::centred);
        }

        for (int k = 0; k < pid::kArpSteps; ++k)
        {
            const bool play = value (pid::lanePlay, k) > 0.5f;
            const float alpha = k < len ? 1.0f : 0.35f;
            const auto ink = (play ? col::ink : col::line.darker (0.15f)).withAlpha (alpha);

            // VEL: 下からの棒
            {
                const auto c = cell (pid::laneVel, k).reduced (4.0f, 3.0f);
                const float h = c.getHeight() * value (pid::laneVel, k);
                g.setColour (ink);
                g.fillRect (c.withTop (c.getBottom() - juce::jmax (1.5f, h)));
            }
            // GATE: 下からの棒。いちばん上（Tie）は赤で、次の拍までつなぐ
            {
                const auto c = cell (pid::laneGate, k).reduced (4.0f, 3.0f);
                const float v = value (pid::laneGate, k);
                const bool tie = params[pid::laneGate][k]->convertFrom0to1 (v) >= df8::Arpeggiator::kTie;
                const float h = c.getHeight() * v;
                g.setColour (tie && play ? col::red.withAlpha (alpha) : ink);
                auto bar = c.withTop (c.getBottom() - juce::jmax (1.5f, h));
                if (tie)
                    bar = bar.withRight (bar.getRight() + 8.0f);  // 次の拍へ伸ばす
                g.fillRect (bar);
            }
            // OCT: 真ん中（0）から上下に
            {
                const auto c = cell (pid::laneOct, k).reduced (4.0f, 3.0f);
                const int oct = juce::roundToInt (params[pid::laneOct][k]->convertFrom0to1 (value (pid::laneOct, k)));
                const float mid = c.getCentreY(), unit = c.getHeight() / 4.0f;
                g.setColour (col::line);
                g.fillRect (c.getX(), mid - 0.5f, c.getWidth(), 1.0f);
                if (oct != 0)
                {
                    g.setColour (ink);
                    const float y = mid - unit * (float) oct;
                    g.fillRect (juce::Rectangle<float> (c.getX(), juce::jmin (y, mid), c.getWidth(), std::abs (y - mid)));
                }
            }
            // STEP: 鳴らす = 塗った四角、休み = 枠だけ
            {
                const auto c = cell (pid::lanePlay, k).reduced (6.0f, 4.0f);
                g.setColour (col::ink.withAlpha (alpha));
                if (play)
                    g.fillRoundedRectangle (c, 2.5f);
                else
                    g.drawRoundedRectangle (c.reduced (0.5f), 2.5f, 1.0f);
            }
        }

        // 4 拍ごとの区切りと段の枠
        for (int lane = 0; lane < pid::kArpLanes; ++lane)
        {
            const auto a = laneArea (lane).toFloat();
            for (int k = 4; k < pid::kArpSteps; k += 4)
            {
                g.setColour (k == 16 ? col::mute.withAlpha (0.7f) : col::line);
                g.fillRect ((float) kLabelW + w * (float) k - 0.5f, a.getY(), 1.0f, a.getHeight());
            }
            g.setColour (col::line);
            g.drawRect (a, 1.0f);
        }
        // 長さの終わり
        {
            const float x = (float) kLabelW + w * (float) len;
            g.setColour (col::red);
            g.fillRect (x - 1.0f, (float) kNumH, 2.0f, (float) (laneArea (pid::lanePlay).getBottom() - kNumH));
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = e.getPosition();
        dragLane = -1;
        lastStep = -1;
        if (p.x < kLabelW)
            return;
        if (p.y < kNumH)  // 番号: そこまでの長さに
        {
            set (lengthParam, lengthParam->convertTo0to1 ((float) (stepAt (p.x) + 1)));
            return;
        }
        for (int lane = 0; lane < pid::kArpLanes; ++lane)
            if (laneArea (lane).expanded (0, 3).contains (p))
                dragLane = lane;
        if (dragLane == pid::lanePlay)
            paintValue = value (pid::lanePlay, stepAt (p.x)) > 0.5f ? 0.0f : 1.0f;  // 最初の拍を反転し、なぞった拍も同じに
        drawAt (p);
    }

    void mouseDrag (const juce::MouseEvent& e) override { drawAt (e.getPosition()); }

    void mouseUp (const juce::MouseEvent&) override
    {
        for (auto* prm : touched)
            prm->endChangeGesture();
        touched.clear();
        dragLane = -1;
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const auto p = e.getPosition();
        for (int lane = 0; lane < pid::kArpLanes; ++lane)
            if (lane != pid::lanePlay && laneArea (lane).expanded (0, 3).contains (p))
            {
                auto* prm = params[lane][stepAt (p.x)];
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (prm->getDefaultValue());
                prm->endChangeGesture();
            }
    }

private:
    DF8Processor& proc;
    juce::RangedAudioParameter* params[pid::kArpLanes][pid::kArpSteps] {};
    juce::RangedAudioParameter* lengthParam = nullptr;
    std::set<juce::RangedAudioParameter*> touched;  // このドラッグで触った値（離したときにまとめて終える）
    int dragLane = -1, lastStep = -1;
    float lastNorm = 0.0f, paintValue = 1.0f;

    void set (juce::RangedAudioParameter* prm, float norm)
    {
        if (touched.insert (prm).second)
            prm->beginChangeGesture();
        if (std::abs (prm->getValue() - norm) > 1.0e-6f)
            prm->setValueNotifyingHost (norm);
    }

    // 段の中の高さを 0〜1 の値に
    float normAt (int lane, int y) const
    {
        const auto a = laneArea (lane).reduced (0, 3);
        float n = juce::jlimit (0.0f, 1.0f, 1.0f - (float) (y - a.getY()) / (float) juce::jmax (1, a.getHeight()));
        if (lane == pid::laneOct)
            n = (float) juce::roundToInt (n * 4.0f) / 4.0f;  // -2〜+2 の 5 段
        if (lane == pid::laneGate && n > 0.96f)
            n = 1.0f;  // いちばん上は Tie にしやすく
        return n;
    }

    void drawAt (juce::Point<int> p)
    {
        if (dragLane < 0)
            return;
        const int k = stepAt (p.x);
        const float n = dragLane == pid::lanePlay ? paintValue : normAt (dragLane, p.y);
        // 速く動かして飛ばした拍も、間を埋める
        const int from = lastStep < 0 ? k : lastStep;
        const int dir = k >= from ? 1 : -1;
        for (int j = from;; j += dir)
        {
            const float t = k == from ? 1.0f : (float) (j - from) / (float) (k - from);
            float v = dragLane == pid::lanePlay || lastStep < 0 ? n : lastNorm + (n - lastNorm) * t;
            if (dragLane == pid::laneOct)
                v = (float) juce::roundToInt (v * 4.0f) / 4.0f;
            set (params[dragLane][j], v);
            if (j == k)
                break;
        }
        lastStep = k;
        lastNorm = n;
    }
};

class ArpView final : public juce::Component, private juce::Timer
{
public:
    explicit ArpView (DF8Processor& p) : proc (p), grid (p)
    {
        const auto& defs = paramDefs();
        auto toggle = [this, &defs] (juce::TextButton& b, int index, juce::Colour on)
        {
            b.setClickingTogglesState (true);
            b.setColour (juce::TextButton::buttonOnColourId, on);
            b.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
            b.setWantsKeyboardFocus (false);
            addAndMakeVisible (b);
            buttonAtts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, defs[(size_t) index].id, b));
        };
        toggle (onButton, pid::arpOn, col::red);
        toggle (latchButton, pid::arpLatch, col::ink);

        for (auto [box, index] : { std::pair<juce::ComboBox*, int> { &modeBox, pid::arpMode }, { &octBox, pid::arpOct }, { &rateBox, pid::arpRate } })
        {
            box->addItemList (defs[(size_t) index].choices, 1);
            box->setWantsKeyboardFocus (false);
            addAndMakeVisible (*box);
            comboAtts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, defs[(size_t) index].id, *box));
        }
        for (auto [s, index] : { std::pair<juce::Slider*, int> { &lengthSlider, pid::arpLen }, { &swingSlider, pid::arpSwing }, { &tempoSlider, pid::arpBpm } })
        {
            s->setSliderStyle (juce::Slider::RotaryVerticalDrag);
            s->setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
            s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
            s->setMouseDragSensitivity (180);
            s->setVelocityModeParameters (0.6, 1, 0.08, true, juce::ModifierKeys::shiftModifier);
            s->setWantsKeyboardFocus (false);
            addAndMakeVisible (*s);
            sliderAtts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, defs[(size_t) index].id, *s));
            s->setDoubleClickReturnValue (true, defs[(size_t) index].def);
        }

        resetButton.setWantsKeyboardFocus (false);
        resetButton.onClick = [this] { proc.resetArpSteps(); };
        addAndMakeVisible (resetButton);
        addAndMakeVisible (grid);
        applyLanguage();
    }

    // 説明を今の言語に入れ直す（最初と、切り替えたとき）
    void applyLanguage()
    {
        for (auto [c, index] : { std::pair<juce::SettableTooltipClient*, int> { &onButton, pid::arpOn }, { &latchButton, pid::arpLatch }, { &modeBox, pid::arpMode },
                                 { &octBox, pid::arpOct }, { &rateBox, pid::arpRate }, { &lengthSlider, pid::arpLen }, { &swingSlider, pid::arpSwing } })
            c->setTooltip (ParamHelp::text (index));
        resetButton.setTooltip (Lang::tr ("全部のステップを初期値に戻す（鳴らす、強さは最大、長さは半分、オクターブの上げ下げなし）",
                                          "Set every step back to play, full velocity, half gate, no octave shift"));
        updateTempoTooltip();
        repaint();
    }

    // ボタンやメニューをクリックしても、キー入力は鍵盤（PC キーボードで弾く）に残す。
    // JUCE は、クリックした部品がキー入力を受けないと、このページの中で受けられる部品（つまみの値の欄）を探して渡すため
    std::unique_ptr<juce::ComponentTraverser> createKeyboardFocusTraverser() override
    {
        struct NoDefault final : juce::KeyboardFocusTraverser
        {
            juce::Component* getDefaultComponent (juce::Component*) override { return nullptr; }
        };
        return std::make_unique<NoDefault>();
    }

    ArpStepGrid& getGrid() { return grid; }  // 確認用ツール向け
    juce::Button& getOnButton() { return onButton; }
    void refreshForTest() { timerCallback(); }

    void visibilityChanged() override
    {
        if (isVisible()) { timerCallback(); startTimerHz (30); }
        else stopTimer();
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
        g.drawText ("ARPEGGIATOR", 10, 6, 200, 14, juce::Justification::centredLeft);

        g.setFont (uiFont (13.0f, juce::Font::bold));
        for (auto& [c, text] : labels())
            g.drawText (text, c->getX() - 6, labelY, c->getWidth() + 12, 16, juce::Justification::centred);

        g.setFont (sentenceFont (12.0f));
        g.drawFittedText (Lang::tr ("段の中をなぞって描く。ダブルクリックで初期値に。\nGATE のいちばん上は Tie（次のステップへつながる）。\n番号をクリックすると、そこまでの長さに。",
                                    "Drag in the lanes to draw; double-click resets a step.\nTop of GATE = Tie (legato into the next step).\nClick a step number to set the length."),
                          hintArea, juce::Justification::centredLeft, 3);
    }

    void resized() override
    {
        // 上の行: 部品の下に名前（ほかの欄のつまみと同じ並び）
        const int cy = 22, comboY = cy + 18;
        labelY = cy + 70;
        int x = 18;
        onButton.setBounds (x, comboY - 2, 64, 30);         x += 64 + 16;
        modeBox.setBounds (x, comboY, 112, 26);             x += 112 + 14;
        octBox.setBounds (x, comboY, 88, 26);               x += 88 + 14;
        rateBox.setBounds (x, comboY, 84, 26);              x += 84 + 14;
        latchButton.setBounds (x, comboY - 2, 64, 30);      x += 64 + 18;
        for (auto* s : { &lengthSlider, &swingSlider, &tempoSlider })
        {
            s->setBounds (x, cy, 72, 70);
            x += 78;
        }
        resetButton.setBounds (getWidth() - 18 - 110, comboY - 2, 110, 30);
        hintArea = { x + 16, comboY - 12, resetButton.getX() - x - 32, 50 };
        grid.setBounds (10, 116, getWidth() - 20, getHeight() - 116 - 8);
    }

private:
    DF8Processor& proc;
    ArpStepGrid grid;
    juce::TextButton onButton { "On" }, latchButton { "Latch" }, resetButton { "Reset Steps" };
    juce::ComboBox modeBox, octBox, rateBox;
    juce::Slider lengthSlider, swingSlider, tempoSlider;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAtts;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAtts;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAtts;
    juce::Rectangle<int> hintArea;
    int labelY = 92;
    std::vector<float> shown;  // 前に描いたときの値（変わったときだけ描き直す）
    float shownHostBpm = -1.0f;

    std::vector<std::pair<juce::Component*, juce::String>> labels()
    {
        const float host = proc.arpHostBpm.load (std::memory_order_relaxed);
        return { { &onButton, "Arp" }, { &modeBox, "Mode" }, { &octBox, "Range" }, { &rateBox, "Rate" },
                 { &lengthSlider, "Length" }, { &swingSlider, "Swing" }, { &tempoSlider, host > 0.0f ? "Tempo (Host)" : "Tempo" } };
    }

    void updateTempoTooltip()
    {
        tempoSlider.setTooltip (shownHostBpm > 0.0f ? Lang::tr ("DAW のテンポに合わせています: ", "Following the host tempo: ") + juce::String (shownHostBpm, 1) + " BPM"
                                                    : ParamHelp::text (pid::arpBpm));
    }

    void timerCallback() override
    {
        // 拍の値・長さ・今の拍が変わったら描き直す
        std::vector<float> now;
        now.reserve (pid::kArpLanes * pid::kArpSteps + 2);
        for (int lane = 0; lane < pid::kArpLanes; ++lane)
            for (int k = 0; k < pid::kArpSteps; ++k)
                now.push_back (grid.value (lane, k));
        now.push_back ((float) grid.length());
        now.push_back ((float) proc.arpStepShown.load (std::memory_order_relaxed));
        if (now != shown)
        {
            shown = std::move (now);
            grid.repaint();
        }
        // DAW のテンポがあるときは、Tempo のつまみは使わない（DAW に合わせる）
        const float host = proc.arpHostBpm.load (std::memory_order_relaxed);
        if ((host > 0.0f) != (shownHostBpm > 0.0f) || std::abs (host - shownHostBpm) > 0.01f)
        {
            shownHostBpm = host;
            tempoSlider.setEnabled (host <= 0.0f);
            tempoSlider.setAlpha (host > 0.0f ? 0.4f : 1.0f);
            updateTempoTooltip();
            repaint();
        }
    }
};
