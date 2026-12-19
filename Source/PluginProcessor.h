#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "SynthEngine.h"

struct ParamDef
{
    const char* id;
    const char* name;
    enum Kind { Lin, Exp, Sq, Choice } kind;
    float a, b, def, step;
    const char* unit; // pct, bi, hz, s, ct, st, mo
    juce::StringArray choices;
};

const std::array<ParamDef, pid::NUM>& paramDefs();

class AetherProcessor : public juce::AudioProcessor
{
public:
    AetherProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Aether-8"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    void randomise();

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;

    // GUI read-out (lock-free)
    static constexpr int scopeSize = 4096;
    float scope[scopeSize] {};
    std::atomic<int> scopePos { 0 };
    std::atomic<int> voiceStates[aether::Engine::N] {};
    std::atomic<float> uiScale { 0.0f };  // 画面の拡大率（0 = まだ決めていない）。状態に保存する

private:
    aether::Engine engine;
    std::array<std::atomic<float>*, pid::NUM> raw {};
    juce::AudioBuffer<float> temp;
    int currentProgram = 0;

    void handleMidi (const juce::MidiMessage& m);
    void setParam (int index, float value);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AetherProcessor)
};
