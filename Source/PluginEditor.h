#pragma once
#include "PluginProcessor.h"

class AetherLook : public juce::LookAndFeel_V4
{
public:
    AetherLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
};

class Scope : public juce::Component, private juce::Timer
{
public:
    explicit Scope (AetherProcessor& p) : proc (p) { startTimerHz (30); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { repaint(); }
    AetherProcessor& proc;
};

class AetherEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AetherEditor (AetherProcessor&);
    ~AetherEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;  // 大きさから拡大率を決め、中身を配置する

    static constexpr int kWidth = 1260, kHeight = 604;  // 拡大率 100% の大きさ
    static constexpr float kMinScale = 0.6f, kMaxScale = 2.0f;
    void setUiScale (float scale);  // 範囲（と画面の大きさ）に収めて大きさを変える

private:
    // 中身はすべてここに置き、拡大率は setTransform でかける（AD-6 と同じ）
    struct Content final : public juce::Component
    {
        std::function<void (juce::Graphics&)> onPaint;
        void paint (juce::Graphics& g) override { if (onPaint) onPaint (g); }
    };

    void paintContent (juce::Graphics&);
    void layoutContent();
    void updateSize();
    void refreshScaleBox();
    float maxScale() const;  // ウィンドウのある画面に収まる拡大率（2 倍まで）
    const juce::Displays::Display* currentDisplay() const;

    struct Control
    {
        int index = 0;
        bool choice = false;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cAtt;
    };
    struct Section { juce::String title; std::vector<int> params; juce::Rectangle<int> bounds; };

    void timerCallback() override;

    AetherProcessor& proc;
    AetherLook look;
    Content content;
    float uiScale = 1.0f, savedScale = -1.0f;
    bool settingSize = false;
    int scaleSaveTicks = 0;
    juce::ComboBox scaleBox;
    std::vector<Section> sections;
    std::vector<std::unique_ptr<Control>> controls;
    juce::ComboBox presetBox;
    juce::TextButton randomButton { "Random" }, panicButton { "Panic" };
    Scope scope;
    juce::MidiKeyboardComponent keyboard;
    juce::Rectangle<int> ledArea;
    int lastStates[aether::Engine::N] {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AetherEditor)
};
