#pragma once
#include "PluginProcessor.h"
#include "UIParts.h"
#include "LibraryView.h"
#include "VoiceSaveDialog.h"
#include "VoiceConfirmDialog.h"
#include "ScopeView.h"
#include "ArpView.h"
#include "FxView.h"
#include "PlayKeyboard.h"
#include "LanguageSwitch.h"
#include "AboutDialog.h"

class DF8Look : public juce::LookAndFeel_V4
{
public:
    DF8Look();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    // マウスを重ねたときの説明: 1 行目（つまみの正式な名前など）は太字
    juce::Rectangle<int> getTooltipBounds (const juce::String& tip, juce::Point<int> pos, juce::Rectangle<int> area) override;
    void drawTooltip (juce::Graphics&, const juce::String& tip, int w, int h) override;
};

class DF8Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DF8Editor (DF8Processor&);
    ~DF8Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;  // 大きさから拡大率を決め、中身を配置する
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override;

    // テストだけが使う画面の広さ（空なら本当の画面）。走らせるパソコンの画面で結果が変わらないように
    static juce::Rectangle<float>& screenForTest() { static juce::Rectangle<float> r; return r; }
    static constexpr int kWidth = 1260, kHeight = 604;  // 拡大率 100% の大きさ（Mini Keyboard を隠したとき）
    static constexpr int kKeyboardH = 64, kKeysH = 8 + kKeyboardH;  // 鍵盤の帯（出すと、この分だけ窓が高くなる）
    static constexpr int kMiniScopeH = 120 + 8;                      // Mini Scope の帯とその上の隙間（同じく）
    int baseHeight() const  // 拡大前の高さ
    {
        return kHeight + (proc.miniKeyboardShown.load() ? kKeysH : 0) + (proc.miniScopeShown.load() ? kMiniScopeH : 0);
    }
    void setMiniKeyboardShown (bool shown);  // 隠しても鍵盤はキー入力を受け続ける（PC キーボードで弾ける）
    void setMiniScopeShown (bool shown);     // 画面下の波形とスペクトル（AD-6・BZ-16 と同じ）
    ScopeView& getMiniScope() { return miniScope; }  // 確認用ツール向け
    void refreshForTool() { timerCallback(); miniScope.refreshForTest(); }  // 紹介動画の書き出し: タイマーの代わりに 1 コマ分を合わせる
    static constexpr float kMinScale = 0.6f, kMaxScale = 2.0f;
    void setUiScale (float scale);  // 範囲（と画面の大きさ）に収めて大きさを変える

    // 音色ファイル（AD-6 と同じ流れ）。編集中なら、手放す前に確認を出す
    void setLibraryShown (bool shown);
    bool isLibraryShown() const { return library.isVisible(); }
    // Scope のページ（AD-6・BZ-16 と同じ）。つまみの 4 段と Mini Scope の帯の場所に開く（Mini Scope はその間は隠す）。
    // Library のページとはどちらか一方だけ
    void setScopeShown (bool shown);
    bool isScopeShown() const { return scopePage.isVisible(); }
    ScopeView& getScopePage() { return scopePage; }  // 確認用ツール向け
    // Arp のページ。Library と同じ場所（つまみの上の 3 段）に開く。Library・Scope とはどれか 1 つだけ
    void setArpShown (bool shown);
    bool isArpShown() const { return arpPage.isVisible(); }
    ArpView& getArpPage() { return arpPage; }  // 確認用ツール向け
    // FX のページ。上の 3 段の場所に、エフェクトのつながりと、全部のエフェクトのつまみを開く
    void setFxShown (bool shown);
    bool isFxShown() const { return fxFlow.isVisible(); }
    FxFlow& getFxFlow() { return fxFlow; }  // 確認用ツール向け
    // Mod のページ。上の 3 段の場所に、LFO 1・LFO 2・アフタータッチ・Poly Mod をまとめて開く
    void setModShown (bool shown);
    bool isModShown() const { return touchMeter.isVisible(); }
    juce::ComboBox& getTuneBox() { return tuneBox; }  // 確認用ツール向け
    void setPcKeyOctave (int octave);  // PC キーボードの Z で鳴る音
    void focusKeyboard();
    void focusKeyboardIfUnclaimed();
    PlayKeyboard& getKeyboard() { return keyboard; }    // 確認用ツール向け
    AboutDialog& getAboutDialog() { return aboutDialog; }  // 確認用ツール向け
    // クリックした部品がキー入力を受けないとき、JUCE がほかの部品（つまみの値の欄など）を探して渡さないように
    std::unique_ptr<juce::ComponentTraverser> createKeyboardFocusTraverser() override { return UIParts::makeNoDefaultTraverser(); }
    void saveVoice();     // 上書き保存。ファイルがない・Factory の音色なら Save As
    void saveVoiceAs();
    void openVoiceFile(); // ファイルを選ぶ画面
    void initVoiceWithConfirm();
    void openVoiceWithConfirm (const juce::File& file);
    void undoOrRedo (bool redo);
    void updateVoiceLabel();  // 音色名と「*」を今の音色に合わせる（タイマーからも）

    // 確認用ツール向け
    LibraryView& getLibrary() { return library; }
    VoiceSaveDialog& getSaveDialog() { return saveDialog; }
    VoiceConfirmDialog& getConfirmDialog() { return confirmDialog; }
    juce::String getVoiceLabelText() const { return voiceNameLabel.getText(); }
    juce::String getStatusText() const { return statusText; }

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
        int index = 0, section = 0;
        bool choice = false;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cAtt;
    };
    struct Section
    {
        juce::String title;
        std::vector<int> params;
        juce::Rectangle<int> bounds;
        int page = 0;                  // 0 = いつもの段、1 = FX のページ、2 = Mod のページ（ページを開いたときだけ出す）
        std::vector<Control*> ctrl {};  // この段のつまみ（params と同じ順）
    };
    static constexpr int kMainSections = 11;    // sections の頭から 11 段がいつもの 4 段。その後ろが FX と Mod のページの段
    static constexpr int kModSections = kMainSections + 6;  // ここから Mod のページの段
    bool isPageShown (int page) const { return page == 1 ? isFxShown() : page == 2 ? isModShown() : true; }
    static constexpr int kLibrarySections = 8;  // Library・Arp・FX のページでは、上の 3 段（VOICE の段より前）を覆う。Scope のページは全部の段
    void updatePageCover();  // ページで覆う段のつまみを隠す・戻す
    // 段を横に並べ、つまみを置く。compact = FX のページ（つまみを小さく、段を低く）
    void layoutRows (const std::vector<std::vector<int>>& rows, int y, bool compact = false);
    static constexpr int kFlowH = 72, kCompactRow = 91;  // FX のページ: つながりの帯と、つまみの段の高さ
    void updateEffectDimming();  // 切ったエフェクトのつまみ、Sync 中の Time を薄く
    void closePagesExcept (juce::Component* keep);
    void showPage (juce::Component& page, juce::TextButton& button, std::atomic<bool>& flag, bool shown);  // どのページにも共通の部分
    bool pageCoversTop() const { return library.isVisible() || arpPage.isVisible() || fxFlow.isVisible() || touchMeter.isVisible(); }

    void timerCallback() override;
    void setStatus (const juce::String& text);
    void confirmDiscard (const juce::String& saveText, const juce::String& discardText,
                         std::function<void()> action, std::function<void()> cancelled = {});
    bool canOverwriteVoice() const;  // 今の音色を、開いているファイルに上書きできるか
    bool overwriteVoice();
    void saveThen (std::function<void()> action, std::function<void()> cancelled);
    void chooseLibraryVoice (const juce::File& file);
    void loadLibraryVoice (const juce::File& file);
    bool dialogShowing() const { return saveDialog.isVisible() || confirmDialog.isVisible() || aboutDialog.isVisible(); }

    DF8Processor& proc;
    DF8Look look;
    juce::TooltipWindow tooltipWindow { this, 700 };  // つまみの正式名や、ボタン・音色名の説明
    Content content;
    float uiScale = 1.0f, savedScale = -1.0f;
    bool settingSize = false;
    int scaleSaveTicks = 0;
    bool scaleChanged() const { return std::abs (uiScale - savedScale) > 0.0005f; }
    void rememberScale();  // 拡大率を settings.json に覚える
    juce::ComboBox scaleBox;
    std::vector<Section> sections;
    std::vector<std::unique_ptr<Control>> controls;
    juce::Label voiceNameLabel;
    juce::TextButton libraryButton { "Library" }, openButton { "Open" }, saveButton { "Save" }, saveAsButton { "Save As" },
        initButton { "Init" }, undoButton { "Undo" }, redoButton { "Redo" }, scopeButton { "Scope" }, arpButton { "Arp" }, fxButton { "FX" }, modButton { "Mod" },
        randomButton { "Random" }, panicButton { "Panic" }, miniKeyboardButton { "Mini Keyboard" }, miniScopeButton { "Mini Scope" };
    juce::TextButton filterBypassButton { "Bypass" };  // FILTER の段の右上
    static constexpr int kFilterSection = 3;
    ScopeView miniScope;
    ScopeView scopePage;
    ArpView arpPage;
    FxFlow fxFlow;
    // Mod のページの TOUCH の段に出す、今のタッチの強さ（鍵盤がアフタータッチを送っているかが分かる）
    struct TouchMeter final : public juce::Component
    {
        float level = 0.0f;
        void set (float v) { if (std::abs (v - level) > 0.004f || (v == 0.0f && level != 0.0f)) { level = v; repaint(); } }
        void paint (juce::Graphics&) override;
    };
    TouchMeter touchMeter;
    juce::ComboBox tuneBox;     // 基準ピッチ（A4）
    float shownTuning = 0.0f;
    void refreshTuneBox();
    bool shownArpOn = false;
    juce::Rectangle<int> pageArea, scopeArea;  // Library・Scope のページの場所
    PlayKeyboard keyboard;
    juce::Label pcKeyLabel;
    juce::ComboBox pcKeyBox;
    LanguageSwitch languageSwitch;
    juce::TextButton aboutButton { "About" };
    int shownLangVersion = -1;
    void applyLanguage();
    struct ClickFocus final : public juce::MouseListener
    {
        explicit ClickFocus (DF8Editor& e) : editor (e) {}
        void mouseDown (const juce::MouseEvent& e) override;
        DF8Editor& editor;
    };
    ClickFocus clickFocus { *this };
    juce::Rectangle<int> ledArea, statusArea;
    int lastStates[df8::Engine::N] {};

    LibraryView library;
    VoiceSaveDialog saveDialog;
    VoiceConfirmDialog confirmDialog;
    AboutDialog aboutDialog;
    std::unique_ptr<juce::FileChooser> fileChooser;
    std::function<void()> pendingAction, pendingCancel;  // 確認の先の動作
    std::function<void()> afterSave, afterSaveCancel;    // 確認から Save As を開いたときの先の動作
    juce::File pendingLoad;                              // Library で選んだ、確認待ちの音色
    juce::String statusText;
    int statusTicks = 0;
    int shownVoiceVersion = -1, shownHistoryVersion = -1;
    bool shownVoiceModified = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DF8Editor)
};
