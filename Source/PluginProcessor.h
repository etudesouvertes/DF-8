#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "SynthEngine.h"
#include "Arpeggiator.h"
#include "VoiceFile.h"
#include "AudioTap.h"

struct ParamDef
{
    const char* id;
    const char* name;
    enum Kind { Lin, Exp, Sq, Choice } kind;
    float a, b, def, step;
    const char* unit; // pct, bi, hz, hpf (hz, lowest = off), s, ct, st, mo
    juce::StringArray choices;
};

const std::array<ParamDef, pid::NUM>& paramDefs();

class DF8Processor : public juce::AudioProcessor,
                     private juce::AudioProcessorParameter::Listener,
                     private juce::Timer
{
public:
    DF8Processor();
    ~DF8Processor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { stopRequested = true; }  // ホストが処理を止めた。片付けは次に音を作るときに（どのスレッドから呼ばれてもよいように）
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "DF-8"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;  // 今の音色の余韻の長さ（Release・ディレイ・リバーブから）

    // DAW のプログラム一覧: 0 = Init、1〜 = 同梱の音色（埋め込んだもの。カテゴリー順・名前順）。AD-6 と同じ。
    //   今と同じ番号を選んだときは何もしない（プロジェクトを開いたときに調整した音を上書きしない）
    int getNumPrograms() override { return 1 + (int) factoryPrograms.size(); }
    int getCurrentProgram() override { return currentProgram.load(); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    void randomise();   // 元に戻すは 1 回分
    void initVoice();   // 全パラメーターを初期値へ。音色名は Init

    // 今の音色（名前・カテゴリー・タグ・メモと、つながっている .df8 ファイル）。メッセージスレッドから使う
    VoiceFile::Info getVoiceInfo() const;
    juce::File getVoiceFile() const;
    int getVoiceVersion() const { return voiceVersion.load(); }  // 音色の情報が変わるたびに増える
    bool isVoiceModified() const;                                // 読み込み・保存のあとに編集したか
    bool saveVoice (const juce::File& file, const VoiceFile::Info& info, juce::String& message);
    bool loadVoice (const juce::File& file, juce::String& message);
    // 整理画面でファイルが動いた・消えた（file が空）・情報欄が書き換わった。編集中かどうかはそのまま
    void relinkVoice (const juce::File& file, const VoiceFile::Info* info);

    // 元に戻す / やり直し（メッセージスレッドから使う。AD-6 と同じ）。
    //   画面のつまみなどの操作（ジェスチャー）1 回、音色の読み込み・Init・Random が 1 回分。
    //   変わった値だけを覚える。音色の読み込みなどは、音色名やファイルとのつながりも戻す
    bool canUndo() const { return ! undoSteps.empty(); }
    bool canRedo() const { return ! redoSteps.empty(); }
    bool undo();
    bool redo();
    void clearHistory();
    int getHistoryVersion() const { return historyVersion.load(); }  // 履歴が変わるたびに増える

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;

    // GUI read-out (lock-free)
    AudioTap scopeTap;  // Mini Scope 用の出力のコピー（左右の平均）
    std::atomic<int> voiceStates[df8::Engine::N] {};
    std::atomic<float> uiScale { 0.0f };  // 画面の拡大率（0 = まだ決めていない）。状態に保存する
    std::atomic<bool> libraryShown { false };  // Library のページを開いているか（画面を作り直しても戻す。保存はしない）
    // 画面下の鍵盤（Mini Keyboard）を出すか。隠しても PC キーボードでは弾ける。プロジェクトに保存する
    std::atomic<bool> miniKeyboardShown { true };
    bool defaultMiniKeyboardShown() const { return wrapperType != wrapperType_VST3; }  // DAW では最初は隠す（BZ-16 と同じ）
    std::atomic<int> pcKeyOctave { pcKey::kDefaultOctave };  // PC キーボードの Z で鳴る音のオクターブ（5 → C4）。プロジェクトに保存する
    std::atomic<bool> miniScopeShown { true };  // 画面下の波形とスペクトル（Mini Scope）を出すか。プロジェクトに保存する
    std::atomic<bool> fxShown { false };     // FX のページを開いているか（同じく）
    std::atomic<bool> modShown { false };    // Mod のページを開いているか（同じく）
    std::atomic<bool> arpShown { false };    // Arp のページを開いているか（画面を作り直しても戻す。保存はしない）
    std::atomic<bool> scopeShown { false };  // Scope のページを開いているか（画面を作り直しても戻す。保存はしない）
    std::atomic<bool> scope3D { false };     // Scope のページを 3D で見るか。プロジェクトに保存する

    // フィルターを一時的に外して聴く（音作りの確認用）。音色にもプロジェクトにも保存しない。
    // 別の音色にしたとき、プロジェクトを開いたとき、画面を閉じたときに元へ戻る。書き出し（オフライン）では効かない
    std::atomic<bool> filterBypass { false };

    // アルペジエーター（画面の表示用）
    std::atomic<int> arpStepShown { -1 };     // 今鳴らしている拍（0〜31）。止まっていれば -1
    std::atomic<float> arpHostBpm { 0.0f };   // DAW のテンポ（分からなければ 0。そのときは Arp Tempo を使う）
    std::atomic<bool> panicWanted { false };  // Panic: 音・余韻・Latch で残した和音を全部止める（次の processBlock で）
    std::atomic<float> touchShown { 0.0f };   // 今のタッチの強さ（0〜1。Mod のページに出す）

    // 基準ピッチ（A4 の周波数）。音色ではなくプロジェクトの設定なので、音色を切り替えても変わらない。
    // 固定にした Osc B は動かない。プロジェクトに保存する
    static constexpr float kMinTuning = 400.0f, kMaxTuning = 480.0f;
    float getTuning() const { return tuning.load(); }
    void setTuning (float hz);
    void resetArpSteps();                     // 拍の値を全部初期値に（元に戻すは 1 回分）

    static constexpr const char* kStartupVoice = "DF SEM Brass.df8";  // 起動したときの音色（同梱の音色のファイル名）

private:
    df8::Engine engine;
    std::atomic<float> tuning { 440.0f };
    std::array<std::atomic<float>*, pid::NUM> raw {};
    juce::AudioBuffer<float> temp;

    void process (juce::AudioBuffer<float>&, juce::MidiBuffer&, bool bypassed);
    void processPart (juce::AudioBuffer<float>&, const juce::MidiBuffer&, int start, int n, bool bypassed);
    juce::MidiBuffer& withoutLongMessages (juce::MidiBuffer&);
    juce::MidiBuffer shortMidi;  // 長いメッセージ（SysEx）を除いた MIDI
    void handleMidi (const juce::MidiMessage& m, bool arpOn);
    void silenceAll();  // 音と余韻をなくす（音を作る側から呼ぶ）
    std::atomic<bool> stopRequested { false };
    float outGain = 1.0f, outGainStep = 0.002f;  // バイパスの切り替わりをつなぐ（0 = 止まっている）

    df8::Arpeggiator arp;
    df8::Arpeggiator::Settings arpSettings;
    bool arpWasOn = false;
    void readArpSettings();
    void setParam (int index, float value);
    void randomiseValues();

    // 今の音色
    void setCurrentVoice (const VoiceFile::Info& info, const juce::File& file, bool modified);
    void applyParsedVoice (VoiceFile::Parsed& parsed, const juce::File& file);
    std::vector<float> allParameterValues() const;  // 全パラメーターの 0〜1 の値（全部が音色に入る）
    juce::CriticalSection voiceLock;
    VoiceFile::Info voiceInfo;
    juce::File voiceFile;
    std::vector<float> voiceSnapshot;  // 読み込み・保存したときの値（編集したかの判定用）
    bool voiceModifiedFlag = false;    // 状態の復元時に「編集済み」だったもの
    std::atomic<int> voiceVersion { 0 };

    // DAW のプログラム一覧
    struct FactoryProgram
    {
        juce::String name, category, fileName;
        const char* data = nullptr;
        int size = 0;
    };
    std::vector<FactoryProgram> factoryPrograms;
    int programFromState (const juce::ValueTree&) const;  // 保存した状態の、DAW のプログラムの番号
    std::atomic<int> currentProgram { 0 }, pendingProgram { -1 };
    void loadFactoryPrograms();
    void applyProgram (int index);
    // 音を作る側から頼まれた切り替えを、メッセージスレッドで行う。triggerAsyncUpdate は音を作る側でメモリを確保するので、こちらから見に行く
    void timerCallback() override;

    // 元に戻す / やり直し
    struct VoiceIdentity
    {
        VoiceFile::Info info;
        juce::File file;
        std::vector<float> snapshot;
        bool modifiedFlag = false;
    };
    struct HistoryStep
    {
        struct Change { int index; float before, after; };  // getParameters() の番号と 0〜1 の値
        std::vector<Change> changes;
        bool voiceChange = false;
        VoiceIdentity before, after;
    };
    static constexpr size_t kMaxHistory = 100;
    std::vector<HistoryStep> undoSteps, redoSteps;
    std::vector<float> stepStartValues;
    VoiceIdentity stepStartIdentity;
    int stepDepth = 0;
    bool stepVoiceChange = false, applyingHistory = false;
    std::atomic<int> historyVersion { 0 };
    void beginStep (bool voiceChange);
    void endStep();
    VoiceIdentity currentIdentity() const;
    void restoreIdentity (const VoiceIdentity& id);
    void applyStep (const HistoryStep& step, bool backwards);
    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int, bool gestureIsStarting) override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DF8Processor)
};
