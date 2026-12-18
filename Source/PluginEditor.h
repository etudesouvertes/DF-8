#pragma once
#include "PluginProcessor.h"

class AetherLook : public juce::LookAndFeel_V4
{
public:
    AetherLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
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
    void resized() override;

private:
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
