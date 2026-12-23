#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "AudioTap.h"
#include "Lang.h"
#include <deque>
#include <functional>

// 色（DF-8 の画面に合わせる。AD-6・BZ-16 の ScopeColours と同じ名前）
namespace ScopeColours {
inline const juce::Colour panel {0xff101417};      // 地（もとの右上の波形表示と同じ黒）
inline const juce::Colour track {0xff343a40};
inline const juce::Colour text {0xffd8dade};
inline const juce::Colour textDim {0xff8a8f99};
inline const juce::Colour carrier {0xffff5a4a};    // 波形（もとの右上の波形表示と同じ赤）
inline const juce::Colour modulator {0xff4fc3d9};  // スペクトル
inline const juce::Colour heading {0xff4b545b};    // Scope ページの見出しと設定の文字（明るい地の上）
inline const juce::Colour headingInk {0xff101214};
}  // namespace ScopeColours

// 2D / 3D の切り替え。灰色の溝に、選んでいる側だけ白いつまみが乗る（赤い点と濃い太字。選んでいない側は灰色の字）
class ViewSwitch final : public juce::Component,
                         public juce::SettableTooltipClient
{
public:
    ViewSwitch() { setMouseCursor (juce::MouseCursor::PointingHandCursor); setWantsKeyboardFocus (false); }

    std::function<void (int)> onChange;  // クリックで選んだとき（0 = 2D、1 = 3D）

    void setSelected (int i) { if (i != selected) { selected = i; repaint(); } }
    int getSelected() const { return selected; }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (juce::Colour (0xffd3d7dc));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (juce::Colour (0xffbcc2c9));
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
        const float w = r.getWidth() / 2.0f;
        for (int i = 0; i < 2; ++i)
        {
            auto seg = juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight());
            const bool on = i == selected;
            if (on)
            {
                auto thumb = seg.reduced (2.0f);
                g.setColour (juce::Colours::black.withAlpha (0.12f));
                g.fillRoundedRectangle (thumb.translated (0.0f, 1.0f), 4.5f);
                g.setColour (juce::Colours::white);
                g.fillRoundedRectangle (thumb, 4.5f);
                g.setColour (juce::Colour (0xffa9b0b8));
                g.drawRoundedRectangle (thumb, 4.5f, 1.0f);
            }
            const auto font = juce::Font (uiFont (13.0f, on ? juce::Font::bold : juce::Font::plain));
            const juce::String label = i == 0 ? "2D" : "3D";
            const float textW = juce::GlyphArrangement::getStringWidth (font, label);
            const float dot = 6.0f, gap = 5.0f;
            const float x = seg.getCentreX() - (dot + gap + textW) / 2.0f;
            if (on)
            {
                g.setColour (juce::Colour (0xffe8352b));
                g.fillEllipse (x, seg.getCentreY() - dot / 2.0f, dot, dot);
            }
            g.setColour (on ? ScopeColours::headingInk : (i == hover ? ScopeColours::heading : juce::Colour (0xff8a9099)));
            g.setFont (font);
            g.drawText (label, juce::Rectangle<float> (x + dot + gap, seg.getY(), textW + 2.0f, seg.getHeight()), juce::Justification::centredLeft, false);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { setHover (segmentAt (e.position)); }
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = segmentAt (e.position);
        if (i == selected) return;
        selected = i;
        repaint();
        if (onChange) onChange (i);
    }

private:
    int selected = 0, hover = -1;
    int segmentAt (juce::Point<float> pt) const { return pt.x < (float) getWidth() / 2.0f ? 0 : 1; }
    void setHover (int i) { if (i != hover) { hover = i; repaint(); } }
};

// 出力の波形とスペクトル。AD-6・BZ-16 の ScopeView を移したもの（色と文言を DF-8 に合わせた）。
// compact = true は画面下の Mini Scope（波形とスペクトルを横に並べ、設定は Auto / Normalize 固定）。
// compact = false は Scope ページ。DF-8 では 2D / 3D を切り替えられる（3D: 過去の波形とスペクトルを奥へ重ねる滝の図）
class ScopeView final : public juce::Component,
                        private juce::Timer
{
public:
    explicit ScopeView (const AudioTap& t, bool isCompact = false) : tap (t), compact (isCompact)
    {
        spanBox.addItemList ({ "Auto (2 cycles)", "2 ms", "5 ms", "10 ms", "20 ms", "50 ms" }, 1);
        spanBox.setSelectedId (1, juce::dontSendNotification);
        spanBox.onChange = [this] { prevValid = false; wake(); };
        addChildComponent (spanBox);
        spanLabel.setText ("Span", juce::dontSendNotification);
        spanLabel.setJustificationType (juce::Justification::centredRight);
        spanLabel.setColour (juce::Label::textColourId, ScopeColours::heading);
        addChildComponent (spanLabel);
        normalizeButton.setToggleState (true, juce::dontSendNotification);
        normalizeButton.onClick = [this] { repaint(); };
        freezeButton.onClick = [this] { wake(); };
        addChildComponent (normalizeButton);
        addChildComponent (freezeButton);
        addChildComponent (viewSwitch);
        applyLanguage();
        viewSwitch.onChange = [this] (int i) { setView3D (i == 1); if (onViewChanged) onViewChanged (i == 1); };
        for (auto* b : { &normalizeButton, &freezeButton })
        {
            b->setColour (juce::ToggleButton::textColourId, ScopeColours::headingInk);
            b->setColour (juce::ToggleButton::tickColourId, ScopeColours::headingInk);
            b->setColour (juce::ToggleButton::tickDisabledColourId, ScopeColours::heading);
            b->setWantsKeyboardFocus (false);
        }
        spanBox.setWantsKeyboardFocus (false);
        for (juce::Component* c : { (juce::Component*) &spanBox, (juce::Component*) &spanLabel, (juce::Component*) &normalizeButton,
                                    (juce::Component*) &freezeButton, (juce::Component*) &viewSwitch })
            c->setVisible (! compact);

        for (int i = 0; i < kFftSize; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) kFftSize);
        specDb.fill (kDbFloor);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        if (compact)
        {
            waveBounds = r.removeFromLeft ((int) (r.getWidth() * 0.4f));
            r.removeFromLeft (6);
            specBounds = r;
            return;
        }
        auto header = r.removeFromTop (30);
        header.removeFromLeft (130);  // 見出し
        viewSwitch.setBounds (header.removeFromLeft (104).reduced (0, 2));
        freezeButton.setBounds (header.removeFromRight (80));
        header.removeFromRight (8);
        normalizeButton.setBounds (header.removeFromRight (100));
        header.removeFromRight (8);
        spanBox.setBounds (header.removeFromRight (140).reduced (0, 3));
        spanLabel.setBounds (header.removeFromRight (50));
        r.removeFromTop (4);
        if (view3D)  // 3D: 左右に並べる
        {
            waveBounds = r.removeFromLeft ((r.getWidth() - 8) / 2);
            r.removeFromLeft (8);
            specBounds = r;
            return;
        }
        waveBounds = r.removeFromTop ((int) (r.getHeight() * 0.42f));
        r.removeFromTop (6);
        specBounds = r;
    }

    // 2D / 3D（Scope ページだけ）。onViewChanged はボタンで切り替えたとき
    // 基準ピッチ（A4 の周波数）: ピークに出す音名をこれに合わせる
    void setTuning (double hz) { tuning = hz; }
    double tuning = 440.0;

    void setView3D (bool on)
    {
        view3D = on && ! compact;
        viewSwitch.setSelected (view3D ? 1 : 0);
        resized();
        repaint();
    }
    bool isView3D() const { return view3D; }
    std::function<void (bool)> onViewChanged;
    int getHistorySize() const { return (int) waveHist.size(); }  // 確認用ツール向け

    void visibilityChanged() override
    {
        if (isVisible())
        {
            startTimerHz (kRefreshHz);
            wake();
            refresh();  // すぐに表示
        }
        else
            stopTimer();
    }

    void applyLanguage()
    {
        viewSwitch.setTooltip (Lang::tr ("2D: 今の波形とスペクトル。3D: 過去 3 秒（手前が今）", "2D: the waveform and spectrum now. 3D: the last 3 seconds, newest in front"));
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace ScopeColours;
        g.setColour (heading);
        g.setFont (uiFont (12.0f, juce::Font::bold));
        if (! compact)
            g.drawText ("OUTPUT SCOPE", getLocalBounds().removeFromTop (30).withTrimmedLeft (4), juce::Justification::centredLeft);
        if (view3D)
        {
            paintWave3D (g);
            paintSpectrum3D (g);
            return;
        }
        paintWave (g);
        paintSpectrum (g);
    }

    // 確認用ツールから 1 回分の更新を呼ぶ。戻り値: 計算して描き直したか
    bool refreshForTest() { return refresh(); }

    void mouseMove (const juce::MouseEvent& e) override { setHover (e.getPosition()); }
    void mouseDrag (const juce::MouseEvent& e) override { setHover (e.getPosition()); }
    void mouseExit (const juce::MouseEvent&) override { setHover ({ -1, -1 }); }

private:
    static constexpr int kFftOrder = 13;
    static constexpr int kFftSize = 1 << kFftOrder;   // 8192
    static constexpr int kHist = 16384;               // 波形の位置合わせ用に読む長さ
    static constexpr int kAcLen = 4096;               // 周期推定に使う長さ
    static constexpr int kDecim = 256;                // 前回の波形との比較点数
    static constexpr float kDbFloor = -96.0f;
    static constexpr float kDbTop = 0.0f;
    static constexpr int kRefreshHz = 20;
    static constexpr float kDecayDbPerTick = 60.0f / (float) kRefreshHz;  // スペクトルが下がる速さ（60 dB/秒）
    static constexpr int kStaleTicks = 2 * kRefreshHz;                     // 新しい音が来なくなってから計算を続ける回数
    static constexpr float kSilence = 1.0e-6f;                             // これ未満は無音（-120 dB）

    const AudioTap& tap;
    const bool compact;
    juce::ComboBox spanBox;
    juce::Label spanLabel;
    juce::ToggleButton normalizeButton { "Normalize" }, freezeButton { "Freeze" };
    ViewSwitch viewSwitch;
    bool view3D = false;

    // 3D の履歴（新しいものが先頭）。更新のたびに 1 枚（20 回/秒 × 60 = 3 秒）
    static constexpr int kHistFrames = 60, kHistPoints = 240;
    using Slice = std::array<float, kHistPoints>;
    std::deque<Slice> waveHist, specHist;
    std::deque<float> wavePeakHist;
    juce::Rectangle<int> waveBounds, specBounds;

    juce::dsp::FFT fft { kFftOrder };
    std::array<float, kFftSize> window {};
    std::vector<float> hist = std::vector<float> (kHist);
    std::vector<float> fftData = std::vector<float> (2 * kFftSize);
    std::array<float, kFftSize / 2 + 1> specDb {};
    double sampleRate = 48000.0;

    std::vector<float> wave;          // 表示中の波形
    std::array<float, kDecim> prev {}; // 前回の波形（間引き）
    bool prevValid = false;
    int prevLen = 0;
    double period = 0.0;              // 推定した周期（サンプル）。0 = 不明
    juce::Point<int> hover { -1, -1 };
    std::int64_t lastWritePos = -1;
    int staleTicks = 0;
    bool idle = false;                // 無音で、スペクトルも下まで落ちた

    //==========================================================================
    void timerCallback() override
    {
        if (isShowing())  // 最小化や、画面が隠れているときは計算しない
            refresh();
    }

    void wake()
    {
        idle = false;
        staleTicks = 0;
    }

    // 無音が続くときと、新しい音が来ないとき（再生が止まって処理が呼ばれないホスト）は、表示を前のままにして計算を省く
    bool refresh()
    {
        if (freezeButton.getToggleState())
            return false;
        const auto w = tap.getWritePos();
        staleTicks = w == lastWritePos ? staleTicks + 1 : 0;
        lastWritePos = w;
        if (staleTicks > kStaleTicks)
            return false;

        sampleRate = tap.sampleRate.load();
        tap.copyLatest (hist.data(), kHist);
        float peak = 0.0f;
        for (auto s : hist)
            peak = juce::jmax (peak, std::abs (s));
        const bool silent = peak < kSilence;
        if (silent && idle)
            return false;

        updateSpectrum();
        updatePeriod();
        updateWave();
        pushHistory();
        idle = silent && *std::max_element (specDb.begin(), specDb.end()) <= kDbFloor;
        repaint();
        return true;
    }

    void updateSpectrum()
    {
        const float* src = hist.data() + (kHist - kFftSize);
        std::fill (fftData.begin(), fftData.end(), 0.0f);
        for (int i = 0; i < kFftSize; ++i)
            fftData[(size_t) i] = src[i] * window[(size_t) i];
        fft.performFrequencyOnlyForwardTransform (fftData.data(), true);
        // ハン窓: 振幅 A の正弦波のピークは A·N/4 → 0 dBFS に合わせる
        const float norm = 4.0f / (float) kFftSize;
        for (size_t k = 0; k < specDb.size(); ++k)
        {
            const float db = juce::jmax (kDbFloor, juce::Decibels::gainToDecibels (fftData[k] * norm, kDbFloor));
            specDb[k] = juce::jmax (db, specDb[k] - kDecayDbPerTick); // 下がるときはゆっくり
        }
    }

    // 自己相関で基本周期を推定（和音や無音では外れることがある）
    void updatePeriod()
    {
        const float* src = hist.data() + (kHist - kAcLen);
        double mean = 0.0, energy = 0.0;
        for (int i = 0; i < kAcLen; ++i)
            mean += src[i];
        mean /= kAcLen;
        std::fill (fftData.begin(), fftData.end(), 0.0f);
        for (int i = 0; i < kAcLen; ++i)
        {
            fftData[(size_t) i] = src[i] - (float) mean;
            energy += (double) fftData[(size_t) i] * fftData[(size_t) i];
        }
        if (energy / kAcLen < 1.0e-8)  // ほぼ無音
            return;

        fft.performRealOnlyForwardTransform (fftData.data());
        for (int k = 0; k < kFftSize; ++k)
        {
            const float re = fftData[(size_t) (2 * k)], im = fftData[(size_t) (2 * k + 1)];
            fftData[(size_t) (2 * k)] = re * re + im * im;
            fftData[(size_t) (2 * k + 1)] = 0.0f;
        }
        fft.performRealOnlyInverseTransform (fftData.data());
        const float r0 = fftData[0];
        if (r0 <= 0.0f)
            return;

        const int minLag = juce::jmax (2, (int) (sampleRate / 5000.0));
        const int maxLag = juce::jmin (kAcLen / 2, (int) (sampleRate / 25.0));
        auto nr = [&] (int lag) { return fftData[(size_t) lag] / r0 * (float) kAcLen / (float) (kAcLen - lag); };

        // 最初に 0 を下回った後の山のうち、最大値の 90% 以上ある最初の山
        int lag = minLag;
        while (lag < maxLag && nr (lag) > 0.0f)
            ++lag;
        float best = 0.0f;
        for (int l = lag; l < maxLag; ++l)
            best = juce::jmax (best, nr (l));
        if (best < 0.3f)
            return;
        for (int l = juce::jmax (lag, 1); l < maxLag - 1; ++l)
        {
            const float a = nr (l - 1), b = nr (l), c = nr (l + 1);
            if (b >= 0.9f * best && b >= a && b >= c)
            {
                const float d = a - 2.0f * b + c;
                period = l + (d < 0.0f ? 0.5f * (a - c) / d : 0.0f);
                return;
            }
        }
    }

    int spanSamples() const
    {
        static constexpr double ms[] = { 0.0, 2.0, 5.0, 10.0, 20.0, 50.0 };
        const int id = juce::jlimit (1, 6, spanBox.getSelectedId());
        double len = id == 1 ? (period > 0.0 ? 2.0 * period : 0.010 * sampleRate) : ms[id - 1] * 0.001 * sampleRate;
        return juce::jlimit (32, kHist / 2, (int) std::round (len));
    }

    // 前回の表示と最もよく重なる位置を選び、波形が止まって見えるようにする
    void updateWave()
    {
        const int w = spanSamples();
        const int search = juce::jlimit (1, kHist - w, period > 0.0 ? (int) std::ceil (period) + 1 : w);
        const int last = kHist - w;  // 最新の位置
        int start = last;

        if (prevValid && prevLen == w)
        {
            double bestScore = -1.0e30;
            for (int s = last; s > last - search; --s)
            {
                double score = 0.0;
                for (int k = 0; k < kDecim; ++k)
                    score += (double) hist[(size_t) (s + k * w / kDecim)] * prev[(size_t) k];
                if (score > bestScore)
                {
                    bestScore = score;
                    start = s;
                }
            }
        }
        else
        {
            // 初回: 上向きのゼロクロス
            for (int s = last; s > last - search; --s)
                if (hist[(size_t) s - 1] < 0.0f && hist[(size_t) s] >= 0.0f)
                {
                    start = s;
                    break;
                }
        }

        wave.assign (hist.begin() + start, hist.begin() + start + w);
        for (int k = 0; k < kDecim; ++k)
            prev[(size_t) k] = wave[(size_t) (k * w / kDecim)];
        prevValid = true;
        prevLen = w;
    }

    //==========================================================================
    void paintWave (juce::Graphics& g)
    {
        using namespace ScopeColours;
        const auto r = waveBounds.toFloat();
        g.setColour (panel);
        g.fillRoundedRectangle (r, 6.0f);
        auto plot = r.reduced (12.0f, 22.0f);
        plot.setTop (r.getY() + 26.0f);  // 見出し（上端から 4〜24px）の下から
        plot.setBottom (r.getBottom() - 10.0f);

        float peak = 0.0f;
        for (auto s : wave)
            peak = juce::jmax (peak, std::abs (s));
        const float scale = normalizeButton.getToggleState() && peak > 1.0e-4f ? 0.95f / peak : 1.0f;

        // 目盛り
        g.setColour (track);
        g.drawHorizontalLine ((int) plot.getCentreY(), plot.getX(), plot.getRight());
        g.setColour (track.withAlpha (0.5f));
        for (float v : { 0.5f, -0.5f, 1.0f, -1.0f })
        {
            const float y = plot.getCentreY() - v * scale * plot.getHeight() * 0.5f;
            if (y >= plot.getY() - 0.5f && y <= plot.getBottom() + 0.5f)
                g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        }

        if (wave.size() > 1)
        {
            juce::Path p;
            const float dx = plot.getWidth() / (float) (wave.size() - 1);
            for (size_t i = 0; i < wave.size(); ++i)
            {
                const float y = plot.getCentreY() - juce::jlimit (-1.05f, 1.05f, wave[i] * scale) * plot.getHeight() * 0.5f;
                if (i == 0)
                    p.startNewSubPath (plot.getX(), y);
                else
                    p.lineTo (plot.getX() + dx * (float) i, y);
            }
            g.setColour (carrier);
            g.strokePath (p, juce::PathStrokeType (1.5f));
        }

        g.setFont (uiFont (12.0f));
        auto head = r.reduced (12.0f, 4.0f).removeFromTop (20.0f);
        g.setColour (text);
        g.drawText ("WAVEFORM", head, juce::Justification::centredLeft);
        juce::String info = juce::String (wave.size() / sampleRate * 1000.0, 1) + " ms";
        if (period > 0.0 && spanBox.getSelectedId() == 1)
            info << "   " << juce::String (sampleRate / period, 1) << " Hz";
        info << "   Peak " << (peak > 1.0e-5f ? juce::String (juce::Decibels::gainToDecibels (peak), 1) + " dB" : "-inf");
        if (scale != 1.0f)
            info << juce::String::fromUTF8 ("   ×") << juce::String (scale, 1);
        g.setColour (textDim);
        g.drawText (info, head, juce::Justification::centredRight);
    }

    float freqToX (float f, juce::Rectangle<float> plot) const
    {
        const float lo = 20.0f, hi = maxFreq();
        return plot.getX() + plot.getWidth() * std::log (f / lo) / std::log (hi / lo);
    }

    float xToFreq (float x, juce::Rectangle<float> plot) const
    {
        const float lo = 20.0f, hi = maxFreq();
        return lo * std::pow (hi / lo, (x - plot.getX()) / plot.getWidth());
    }

    float maxFreq() const { return (float) juce::jmin (20000.0, sampleRate * 0.5); }
    float dbToY (float db, juce::Rectangle<float> plot) const
    {
        return juce::jmap (juce::jlimit (kDbFloor, kDbTop, db), kDbTop, kDbFloor, plot.getY(), plot.getBottom());
    }

    juce::Rectangle<float> specPlot() const
    {
        const auto r = specBounds.toFloat();
        // top: 見出し（上端から 4〜24px）と 0 dB の目盛りの文字が重ならない高さ。bottom: 周波数の目盛りの文字（下端から 4〜18px）が収まる高さ
        const float top = compact ? 31.0f : 26.0f, bottom = compact ? 18.0f : 22.0f, left = compact ? 34.0f : 44.0f;
        return { r.getX() + left, r.getY() + top, r.getWidth() - left - 12.0f, r.getHeight() - top - bottom };
    }

    float binToFreq (float bin) const { return bin * (float) sampleRate / (float) kFftSize; }

    void paintSpectrum (juce::Graphics& g)
    {
        using namespace ScopeColours;
        const auto r = specBounds.toFloat();
        g.setColour (panel);
        g.fillRoundedRectangle (r, 6.0f);
        const auto plot = specPlot();

        // 目盛り
        g.setFont (uiFont (10.0f));
        for (float db = kDbTop; db >= kDbFloor; db -= (compact ? 24.0f : 12.0f))
        {
            const float y = dbToY (db, plot);
            g.setColour (track.withAlpha (0.6f));
            g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
            g.setColour (textDim);
            g.drawText (juce::String ((int) db), juce::Rectangle<float> (plot.getX() - 40.0f, y - 7.0f, 36.0f, 14.0f), juce::Justification::centredRight);
        }
        for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f, 20000.0f })
        {
            if (f > maxFreq())
                continue;
            const float x = freqToX (f, plot);
            g.setColour (track.withAlpha (0.6f));
            g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
            g.setColour (textDim);
            const auto label = f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f);
            g.drawText (label, juce::Rectangle<float> (x - 20.0f, plot.getBottom() + 4.0f, 40.0f, 14.0f), juce::Justification::centred);
        }

        // 1ピクセルの範囲に複数のビンがあれば最大値、なければ隣のビンと直線でつなぐ
        juce::Path line;
        const int x0 = (int) plot.getX(), x1 = (int) plot.getRight();
        const float binHz = (float) sampleRate / (float) kFftSize;
        for (int x = x0; x <= x1; ++x)
        {
            const float fa = xToFreq ((float) x - 0.5f, plot), fb = xToFreq ((float) x + 0.5f, plot);
            const int ba = (int) std::ceil (fa / binHz), bb = (int) std::floor (fb / binHz);
            float db;
            if (bb >= ba)
            {
                db = kDbFloor;
                for (int b = ba; b <= bb && b < (int) specDb.size(); ++b)
                    db = juce::jmax (db, specDb[(size_t) b]);
            }
            else
            {
                const float pos = xToFreq ((float) x, plot) / binHz;
                const int b = juce::jlimit (0, (int) specDb.size() - 2, (int) pos);
                db = juce::jmap (pos - (float) b, specDb[(size_t) b], specDb[(size_t) b + 1]);
            }
            const float y = dbToY (db, plot);
            if (x == x0)
                line.startNewSubPath ((float) x, y);
            else
                line.lineTo ((float) x, y);
        }
        juce::Path fill (line);
        fill.lineTo (plot.getRight(), plot.getBottom());
        fill.lineTo (plot.getX(), plot.getBottom());
        fill.closeSubPath();
        g.setColour (modulator.withAlpha (0.18f));
        g.fillPath (fill);
        g.setColour (modulator);
        g.strokePath (line, juce::PathStrokeType (1.4f));

        g.setFont (uiFont (12.0f));
        auto head = r.reduced (12.0f, 4.0f).removeFromTop (20.0f);
        g.setColour (text);
        g.drawText ("SPECTRUM", head, juce::Justification::centredLeft);

        // マウス位置の近くのピーク
        if (plot.contains (hover.toFloat()))
        {
            const float fa = xToFreq ((float) hover.x - 6.0f, plot), fb = xToFreq ((float) hover.x + 6.0f, plot);
            int best = juce::jlimit (1, (int) specDb.size() - 2, (int) std::round (xToFreq ((float) hover.x, plot) / binHz));
            for (int b = juce::jmax (1, (int) (fa / binHz)); b <= (int) (fb / binHz) + 1 && b < (int) specDb.size() - 1; ++b)
                if (specDb[(size_t) b] > specDb[(size_t) best])
                    best = b;
            // 放物線補間で周波数を細かく
            const float a = specDb[(size_t) best - 1], b0 = specDb[(size_t) best], c = specDb[(size_t) best + 1];
            const float d = a - 2.0f * b0 + c;
            const float offs = (d < 0.0f && b0 >= a && b0 >= c) ? juce::jlimit (-0.5f, 0.5f, 0.5f * (a - c) / d) : 0.0f;
            const float f = binToFreq ((float) best + offs);
            const float peakDb = b0 - 0.25f * (a - c) * offs;

            const float px = freqToX (juce::jmax (20.0f, f), plot), py = dbToY (peakDb, plot);
            g.setColour (text.withAlpha (0.35f));
            g.drawVerticalLine ((int) px, plot.getY(), plot.getBottom());
            g.setColour (text);
            g.fillEllipse (px - 3.0f, py - 3.0f, 6.0f, 6.0f);

            const double midi = 69.0 + 12.0 * std::log2 (juce::jmax (1.0f, f) / tuning);
            const int note = (int) std::round (midi);
            const int cents = (int) std::round ((midi - note) * 100.0);
            juce::String s;
            s << juce::String (f, f < 1000.0f ? 1 : 0) << " Hz   "
              << juce::MidiMessage::getMidiNoteName (juce::jlimit (0, 127, note), true, true, 4)  // 画面下の鍵盤と同じ（ノート 60 = C4）
              << (cents >= 0 ? " +" : " ") << cents << "c   "
              << juce::String (peakDb, 1) << " dB";
            g.setColour (textDim);
            g.drawText (s, head, juce::Justification::centredRight);
        }
        else
        {
            g.setColour (textDim);
            g.setFont (sentenceFont (12.0f));
            g.drawText (Lang::tr ("マウスを重ねると、近くの山の周波数を表示", "Hover to show the peak frequency"), head, juce::Justification::centredRight);
        }
    }

    //==========================================================================
    // 3D（滝の図）: 今の波形とスペクトルを履歴の先頭に足す
    void pushHistory()
    {
        Slice w {}, sp {};
        float peak = 0.0f;
        for (auto v : wave)
            peak = juce::jmax (peak, std::abs (v));
        if (wave.size() > 1)
            for (int k = 0; k < kHistPoints; ++k)
            {
                const float pos = (float) k * (float) (wave.size() - 1) / (float) (kHistPoints - 1);
                const int i = juce::jmin ((int) pos, (int) wave.size() - 2);
                w[(size_t) k] = juce::jmap (pos - (float) i, wave[(size_t) i], wave[(size_t) i + 1]);
            }
        // スペクトル: 対数の周波数で kHistPoints 点。その幅に入るビンの最大値
        const float lo = 20.0f, hi = maxFreq(), binHz = (float) sampleRate / (float) kFftSize;
        for (int k = 0; k < kHistPoints; ++k)
        {
            const float fa = lo * std::pow (hi / lo, ((float) k - 0.5f) / (float) (kHistPoints - 1));
            const float fb = lo * std::pow (hi / lo, ((float) k + 0.5f) / (float) (kHistPoints - 1));
            const int ba = juce::jmax (1, (int) std::floor (fa / binHz)), bb = juce::jmax (ba, (int) std::ceil (fb / binHz));
            float db = kDbFloor;
            for (int b = ba; b <= bb && b < (int) specDb.size(); ++b)
                db = juce::jmax (db, specDb[(size_t) b]);
            sp[(size_t) k] = db;
        }
        waveHist.push_front (w);
        specHist.push_front (sp);
        wavePeakHist.push_front (peak);
        while ((int) waveHist.size() > kHistFrames)
        {
            waveHist.pop_back();
            specHist.pop_back();
            wavePeakHist.pop_back();
        }
    }

    // 奥行きの付け方: 手前の 1 枚が plot の左下、古いものほど右上へ
    struct Depth { juce::Rectangle<float> front; float dx, dy; };
    static Depth depthFor (juce::Rectangle<float> plot, float sliceHeight)
    {
        const float fw = plot.getWidth() * 0.74f, fh = plot.getHeight() * sliceHeight;
        const float n = (float) (kHistFrames - 1);
        return { { plot.getX(), plot.getBottom() - fh, fw, fh }, (plot.getWidth() - fw) / n, -(plot.getHeight() - fh) / n };
    }

    // 1 枚を描く。下を地の色で塗って、奥の線を隠す（隠れ線消去）
    template <typename ValueToY>
    static void drawSlice (juce::Graphics& g, const Slice& s, juce::Rectangle<float> frame, juce::Colour line, float alpha, float thickness, ValueToY toY)
    {
        juce::Path p;
        for (int k = 0; k < kHistPoints; ++k)
        {
            const float x = frame.getX() + frame.getWidth() * (float) k / (float) (kHistPoints - 1);
            const float y = toY (s[(size_t) k], frame);
            if (k == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        juce::Path fill (p);
        fill.lineTo (frame.getRight(), frame.getBottom());
        fill.lineTo (frame.getX(), frame.getBottom());
        fill.closeSubPath();
        g.setColour (ScopeColours::panel);
        g.fillPath (fill);
        g.setColour (line.withAlpha (alpha * 0.10f));
        g.fillPath (fill);
        g.setColour (line.withAlpha (alpha));
        g.strokePath (p, juce::PathStrokeType (thickness));
    }

    void paintWave3D (juce::Graphics& g)
    {
        using namespace ScopeColours;
        const auto r = waveBounds.toFloat();
        g.setColour (panel);
        g.fillRoundedRectangle (r, 6.0f);
        const auto plot = juce::Rectangle<float> (r.getX() + 12.0f, r.getY() + 30.0f, r.getWidth() - 24.0f, r.getHeight() - 40.0f);
        const auto d = depthFor (plot, 0.42f);
        float peak = 0.0f;
        for (auto v : wavePeakHist)
            peak = juce::jmax (peak, v);
        const float scale = normalizeButton.getToggleState() && peak > 1.0e-4f ? 0.95f / peak : 1.0f;
        auto toY = [scale] (float v, juce::Rectangle<float> f) { return f.getCentreY() - juce::jlimit (-1.05f, 1.05f, v * scale) * f.getHeight() * 0.5f; };
        // 奥行きの目安（手前と奥の枠の角をつなぐ線）
        g.setColour (track.withAlpha (0.7f));
        const auto back = d.front.translated (d.dx * (kHistFrames - 1), d.dy * (kHistFrames - 1));
        g.drawLine ({ d.front.getX(), d.front.getCentreY(), back.getX(), back.getCentreY() }, 1.0f);
        g.drawLine ({ d.front.getRight(), d.front.getCentreY(), back.getRight(), back.getCentreY() }, 1.0f);
        for (int i = (int) waveHist.size() - 1; i >= 0; --i)
        {
            const float age = (float) i / (float) (kHistFrames - 1);
            drawSlice (g, waveHist[(size_t) i], d.front.translated (d.dx * (float) i, d.dy * (float) i), carrier,
                       i == 0 ? 1.0f : 0.15f + 0.6f * (1.0f - age), i == 0 ? 1.8f : 1.0f, toY);
        }
        g.setFont (uiFont (12.0f));
        auto head = r.reduced (12.0f, 4.0f).removeFromTop (20.0f);
        g.setColour (text);
        g.drawText ("WAVEFORM 3D", head, juce::Justification::centredLeft);
        juce::String info = "last " + juce::String ((double) kHistFrames / kRefreshHz, 0) + " s, newest in front";
        if (period > 0.0 && spanBox.getSelectedId() == 1)
            info << "   " << juce::String (sampleRate / period, 1) << " Hz";
        g.setColour (textDim);
        g.drawText (info, head, juce::Justification::centredRight);
    }

    void paintSpectrum3D (juce::Graphics& g)
    {
        using namespace ScopeColours;
        const auto r = specBounds.toFloat();
        g.setColour (panel);
        g.fillRoundedRectangle (r, 6.0f);
        const auto plot = juce::Rectangle<float> (r.getX() + 12.0f, r.getY() + 30.0f, r.getWidth() - 24.0f, r.getHeight() - 52.0f);
        const auto d = depthFor (plot, 0.5f);
        auto toY = [] (float db, juce::Rectangle<float> f)
        {
            return juce::jmap (juce::jlimit (kDbFloor, kDbTop, db), kDbFloor, kDbTop, f.getBottom(), f.getY());
        };
        const auto back = d.front.translated (d.dx * (kHistFrames - 1), d.dy * (kHistFrames - 1));
        g.setColour (track.withAlpha (0.7f));
        g.drawLine ({ d.front.getX(), d.front.getBottom(), back.getX(), back.getBottom() }, 1.0f);
        g.drawLine ({ d.front.getRight(), d.front.getBottom(), back.getRight(), back.getBottom() }, 1.0f);
        for (int i = (int) specHist.size() - 1; i >= 0; --i)
        {
            const float age = (float) i / (float) (kHistFrames - 1);
            drawSlice (g, specHist[(size_t) i], d.front.translated (d.dx * (float) i, d.dy * (float) i), modulator,
                       i == 0 ? 1.0f : 0.15f + 0.6f * (1.0f - age), i == 0 ? 1.6f : 1.0f, toY);
        }
        // 手前の枠の下に周波数の目盛り
        g.setFont (uiFont (10.0f));
        const float lo = 20.0f, hi = maxFreq();
        for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f, 20000.0f })
        {
            if (f > hi) continue;
            const float x = d.front.getX() + d.front.getWidth() * std::log (f / lo) / std::log (hi / lo);
            g.setColour (track);
            g.drawVerticalLine ((int) x, d.front.getBottom(), d.front.getBottom() + 4.0f);
            g.setColour (textDim);
            const auto label = f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f);
            g.drawText (label, juce::Rectangle<float> (x - 20.0f, d.front.getBottom() + 5.0f, 40.0f, 14.0f), juce::Justification::centred);
        }
        g.setFont (uiFont (12.0f));
        auto head = r.reduced (12.0f, 4.0f).removeFromTop (20.0f);
        g.setColour (text);
        g.drawText ("SPECTRUM 3D", head, juce::Justification::centredLeft);
        g.setColour (textDim);
        g.drawText ("0 to -96 dB, 20 Hz to " + juce::String (hi / 1000.0f, 0) + " kHz", head, juce::Justification::centredRight);
    }

    void setHover (juce::Point<int> p)
    {
        if (p != hover)
        {
            hover = p;
            repaint (specBounds);
        }
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScopeView)
};
