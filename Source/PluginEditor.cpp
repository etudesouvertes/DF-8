#include "PluginEditor.h"
#include "AppSettings.h"
#include "FactoryVoices.h"
#include "ParamHelp.h"

static constexpr float kChoiceWeight = 1.6f;
static constexpr int W = DF8Editor::kWidth, H = DF8Editor::kHeight, M = 14, HEAD = 64, ROW = 118, GAP = 8;

//==============================================================================
DF8Look::DF8Look()
{
    setColour (juce::ComboBox::backgroundColourId, col::bg);
    setColour (juce::ComboBox::outlineColourId, col::line);
    setColour (juce::ComboBox::textColourId, col::ink);
    setColour (juce::ComboBox::arrowColourId, col::mute);
    setColour (juce::PopupMenu::backgroundColourId, col::mod);
    setColour (juce::PopupMenu::textColourId, col::ink);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::red);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TextButton::buttonColourId, col::mod);
    setColour (juce::TextButton::textColourOffId, col::ink);
    setColour (juce::Label::textColourId, col::ink);
    setColour (juce::Slider::textBoxTextColourId, col::mute);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, col::red.withAlpha (0.3f));
    // 音色のライブラリー（文字の入力欄・一覧・スクロールバー）
    setColour (juce::TextEditor::highlightColourId, col::red.withAlpha (0.25f));
    setColour (juce::TextEditor::highlightedTextColourId, col::ink);
    setColour (juce::TextEditor::focusedOutlineColourId, col::red);
    setColour (juce::CaretComponent::caretColourId, col::ink);
    setColour (juce::ListBox::outlineColourId, col::line);
    setColour (juce::ScrollBar::thumbColourId, col::line.darker (0.2f));
    setColour (juce::TooltipWindow::backgroundColourId, col::ink);
    setColour (juce::TooltipWindow::textColourId, juce::Colours::white);
}

void DF8Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const auto b = juce::Rectangle<int> (x, y, w, h).toFloat();
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f - 3.0f;
    const auto c = b.getCentre();
    const float angle = start + pos * (end - start);
    const float from = (bool) s.getProperties()["bi"] ? (start + end) * 0.5f : start;

    juce::Path track;
    track.addCentredArc (c.x, c.y, r, r, 0.0f, start, end, true);
    g.setColour (col::line);
    g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (std::abs (angle - from) > 0.01f)
    {
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, r, r, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (col::red);
        g.strokePath (arc, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const float kr = r - 6.0f;
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillEllipse (c.x - kr, c.y - kr + 1.5f, kr * 2, kr * 2);
    g.setColour (col::knob);
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (juce::Colours::white);
    const auto tip = c.getPointOnCircumference (kr - 2.0f, angle);
    const auto mid = c.getPointOnCircumference (kr * 0.25f, angle);
    g.drawLine ({ mid, tip }, 2.4f);
}

void DF8Look::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto b = juce::Rectangle<int> (0, 0, w, h).toFloat().reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (b, 5.0f);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (b, 5.0f, 1.0f);
    juce::Path p;
    const float cx = (float) w - 10.0f, cy = (float) h * 0.5f;
    p.startNewSubPath (cx - 4.0f, cy - 2.0f);
    p.lineTo (cx, cy + 2.0f);
    p.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId).withAlpha (box.isEnabled() ? 1.0f : 0.3f));
    g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Font DF8Look::getComboBoxFont (juce::ComboBox& box)
{
    return uiFont (juce::jmin (15.0f, (float) box.getHeight() * 0.52f));
}

void DF8Look::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (2, 1, box.getWidth() - 20, box.getHeight() - 2);  // 右の 18px は矢印
    label.setFont (getComboBoxFont (box));
}

juce::Font DF8Look::getTextButtonFont (juce::TextButton& b, int h)
{
    for (const auto c : b.getButtonText())
        if (c >= 0x3000)  // 日本語の文言
            return sentenceFont (juce::jmin (13.0f, (float) h * 0.5f));
    return uiFont (juce::jmin (16.0f, (float) h * 0.6f));
}

static juce::TextLayout layoutTooltip (const juce::String& tip)
{
    const auto head = tip.upToFirstOccurrenceOf ("\n", false, false), rest = tip.fromFirstOccurrenceOf ("\n", true, false);
    juce::AttributedString s;
    s.setJustification (juce::Justification::centredLeft);
    s.append (head, rest.isEmpty() ? sentenceFont (13.0f) : sentenceFont (13.0f, juce::Font::bold), juce::Colours::white);
    s.append (rest, sentenceFont (13.0f), juce::Colours::white);
    juce::TextLayout layout;
    layout.createLayoutWithBalancedLineLengths (s, 400.0f);
    return layout;
}

juce::Rectangle<int> DF8Look::getTooltipBounds (const juce::String& tip, juce::Point<int> pos, juce::Rectangle<int> area)
{
    const auto layout = layoutTooltip (tip);
    const int w = (int) std::ceil (layout.getWidth()) + 18, h = (int) std::ceil (layout.getHeight()) + 12;
    return juce::Rectangle<int> (pos.x > area.getCentreX() ? pos.x - (w + 12) : pos.x + 24,
                                 pos.y > area.getCentreY() ? pos.y - (h + 6) : pos.y + 6, w, h).constrainedWithin (area);
}

void DF8Look::drawTooltip (juce::Graphics& g, const juce::String& tip, int w, int h)
{
    g.setColour (findColour (juce::TooltipWindow::backgroundColourId));
    g.fillRoundedRectangle (0.0f, 0.0f, (float) w, (float) h, 4.0f);
    layoutTooltip (tip).draw (g, juce::Rectangle<int> (w, h).toFloat().reduced (9.0f, 6.0f));
}

juce::Label* DF8Look::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (uiFont (12.5f));
    l->setColour (juce::Label::textColourId, col::mute);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    // 数を打ち込み終えたら、キー入力を鍵盤へ戻す（入力欄が消えてから）
    l->onEditorHide = [safe = juce::Component::SafePointer<juce::Label> (l)]
    {
        juce::MessageManager::callAsync ([safe]
        {
            if (safe != nullptr)
                if (auto* ed = safe->findParentComponentOfClass<DF8Editor>())
                    ed->focusKeyboard();
        });
    };
    return l;
}

//==============================================================================
DF8Editor::DF8Editor (DF8Processor& p)
    : AudioProcessorEditor (&p), proc (p), miniScope (p.scopeTap, true), scopePage (p.scopeTap), arpPage (p), fxFlow (p),
      keyboard (p.keyboardState), aboutDialog (p.wrapperType)
{
    setLookAndFeel (&look);
    addAndMakeVisible (content);
    content.onPaint = [this] (juce::Graphics& g) { paintContent (g); };
    // 最初の拡大率: プロジェクト → settings.json → 100%（AD-6 と同じ）
    if (proc.uiScale.load() > 0.0f)
        uiScale = proc.uiScale.load();
    else if (const auto saved = AppSettings::read().getProperty ("uiScale", {}); saved.isDouble() || saved.isInt())
        uiScale = (float) (double) saved;
    uiScale = juce::jlimit (kMinScale, kMaxScale, uiScale);
    savedScale = uiScale;
    setResizable (true, true);  // 右下の角のドラッグ（DAW が受け付ければ、窓の縁でも）
    using namespace pid;
    sections = {
        { "OSC A", { o1w, o1o, o1pw, o1l, sub }, {} },
        { "OSC B", { o2w, o2o, o2s, o2f, o2k, o2hz, o2pw, o2l, sync }, {} },
        { "OSC C / RING / NOISE", { o3w, o3o, o3f, o3l, ring, noise }, {} },
        { "FILTER", { ft, fsm, fc, fr, fdr, fenv, fkey, fvel, fmo, hpf }, {} },
        { "FILTER ENV", { fa, fd, fs, frl }, {} },
        { "AMP ENV", { aa, ad, as, ar, avel }, {} },
        { "POLY MOD", { pmFe, pmO2, pmF, pmPW, pmC }, {} },
        { "LFO", { lw, lwh, lsy, lr, lp, lf, lpw, ldl, la }, {} },
        { "VOICE", { vm, stk, ud, gl, vin, spr, pb }, {} },
        { "OUTPUT", { cho, drv, dt, dfb, dmx, vol }, {} },
        { "REVERB", { rvt, rvd, rvm }, {} },
        // FX のページ（kMainSections から。つながりの順）
        { "DRIVE", { drt, drv, drn }, {}, 1 },
        { "EQ", { eqLo, eqMid, eqMf, eqHi }, {}, 1 },
        { "PHASER", { phSt, phS, phR, phD, phF, phM }, {}, 1 },
        { "CHORUS", { cho, chR, chD, chM }, {}, 1 },
        { "DELAY", { dmd, dsy, dt, dfb, dhc, dlc, dwo, dmx }, {}, 1 },
        { "REVERB", { rvt, rvp, rvd, rvn, rvl, rvm }, {}, 1 },
        // Mod のページ（kModSections から）
        { "LFO 1", { lw, lsy, lr, ldl, lwh, lp, lf, lpw, la }, {}, 2 },
        { "LFO 2", { l2w, l2s, l2r, l2p, l2f, l2pw, l2a }, {}, 2 },
        { "TOUCH", { tcs, tcf, tcv, tcl }, {}, 2 },
        { "POLY MOD", { pmFe, pmO2, pmF, pmPW, pmC }, {}, 2 },
    };
    static const char* shortNames[] = {
        "Wave", "Octave", "PW", "Level", "Sub",
        "Wave", "Octave", "Semi", "Fine", "PW", "Level", "Sync A>B",
        "Wave", "Octave", "Fine", "Level", "Ring", "Noise",
        "Model", "SEM out", "Cutoff", "Reso", "Drive", "Env", "Key", "Vel", "Morph", "HPF",
        "Attack", "Decay", "Sustain", "Release",
        "Attack", "Decay", "Sustain", "Release", "Vel",
        "Filt env", "Osc B", "> Freq A", "> PW A", "> Filter",
        "Wave", "Depth by", "Rate", "Pitch", "Filter", "PW", "Delay", "Amp",
        "Mode", "Detune", "Glide", "Vintage", "Spread", "Bend",
        "Chorus", "Drive", "Delay", "Feedback", "Mix", "Type", "Decay", "Mix", "Volume" };

    // FX のページでの名前（いつもの段では「Delay」「Chorus」などと出すもの）
    auto fxName = [] (int idx) -> juce::String
    {
        switch (idx)
        {
            case dmd: case cho: return "Mode";
            case dsy: case phS: return "Sync";
            case eqLo: return "Low";
            case eqMid: return "Mid";
            case eqMf: return "Mid Freq";
            case eqHi: return "High";
            case phSt: return "Stages";
            case phR: case chR: return "Rate";
            case phD: case chD: return "Depth";
            case drt: return "Type";
            case drn: return "Tone";
            case phF: return "Feedback";
            case phM: case chM: return "Mix";
            case dt:  return "Time";
            case dhc: return "Hi Cut";
            case dlc: case rvl: return "Lo Cut";
            case dwo: return "Wow";
            case dmx: case rvm: return "Mix";
            case rvp: return "Pre-delay";
            case rvn: return "Tone";
            case drv: return "Amount";
            default:  return {};
        }
    };

    // あとから足した、いつもの段と Mod のページのつまみの名前
    auto laterName = [] (int idx) -> juce::String
    {
        switch (idx)
        {
            case o2k: return "Key";
            case o2hz: return "Freq";
            case lsy: case l2s: return "Sync";
            case l2w: return "Wave";
            case l2r: return "Rate";
            case l2p: return "Pitch";
            case l2f: case tcf: return "Filter";
            case l2pw: return "PW";
            case l2a: return "Amp";
            case tcs: return "Source";
            case tcv: return "Vibrato";
            case tcl: return "Level";
            case stk: return "Stack";
            default: return {};
        }
    };

    const auto& defs = paramDefs();
    for (size_t si = 0; si < sections.size(); ++si)
        for (int idx : sections[si].params)
        {
            auto c = std::make_unique<Control>();
            c->index = idx;
            c->section = (int) si;
            const auto& d = defs[(size_t) idx];
            c->choice = d.kind == ParamDef::Choice;
            juce::String name = sections[si].page == 1 ? fxName (idx) : juce::String();
            if (name.isEmpty()) name = laterName (idx);
            if (name.isEmpty())
                name = idx < (int) std::size (shortNames) ? juce::String (shortNames[idx]) : juce::String (d.name);
            c->label = std::make_unique<juce::Label> ("", name);
            c->label->setJustificationType (juce::Justification::centred);
            c->label->setFont (uiFont (13.0f, juce::Font::bold));
            content.addAndMakeVisible (*c->label);
            if (c->choice)
            {
                c->combo = std::make_unique<juce::ComboBox>();
                c->combo->addItemList (d.choices, 1);
                content.addAndMakeVisible (*c->combo);
                c->cAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, d.id, *c->combo);
            }
            else
            {
                c->slider = std::make_unique<juce::Slider> (juce::Slider::RotaryVerticalDrag, juce::Slider::TextBoxBelow);
                c->slider->setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
                c->slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
                c->slider->setMouseDragSensitivity (180);
                c->slider->setVelocityModeParameters (0.6, 1, 0.08, true, juce::ModifierKeys::shiftModifier);
                c->slider->getProperties().set ("bi", d.a < 0);
                content.addAndMakeVisible (*c->slider);
                c->sAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, d.id, *c->slider);
                c->slider->setDoubleClickReturnValue (true, d.def);
            }
            sections[si].ctrl.push_back (c.get());
            controls.push_back (std::move (c));
        }

    FactoryVoices::install();  // 同梱の音色を Voices\Factory へ（初回と、更新で増えた・変わった分だけ）

    // 音色名（クリックで Library のページへ）と、音色ファイルの操作（AD-6 と同じ）
    voiceNameLabel.setFont (uiFont (17.0f, juce::Font::bold));
    voiceNameLabel.setColour (juce::Label::backgroundColourId, col::mod);
    voiceNameLabel.setColour (juce::Label::outlineColourId, col::line);
    voiceNameLabel.setColour (juce::Label::textColourId, col::ink);
    voiceNameLabel.setBorderSize ({ 1, 10, 1, 8 });
    voiceNameLabel.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    voiceNameLabel.addMouseListener (this, false);
    content.addAndMakeVisible (voiceNameLabel);
    libraryButton.setClickingTogglesState (true);
    libraryButton.setColour (juce::TextButton::buttonOnColourId, col::ink);
    libraryButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    libraryButton.onClick = [this] { setLibraryShown (libraryButton.getToggleState()); };
    scopeButton.setClickingTogglesState (true);
    scopeButton.setColour (juce::TextButton::buttonOnColourId, col::ink);
    scopeButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    scopeButton.onClick = [this] { setScopeShown (scopeButton.getToggleState()); };
    arpButton.setClickingTogglesState (true);
    arpButton.setColour (juce::TextButton::buttonOnColourId, col::ink);
    arpButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    arpButton.onClick = [this] { setArpShown (arpButton.getToggleState()); };
    fxButton.setClickingTogglesState (true);
    fxButton.setColour (juce::TextButton::buttonOnColourId, col::ink);
    fxButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    fxButton.onClick = [this] { setFxShown (fxButton.getToggleState()); };
    modButton.setClickingTogglesState (true);
    modButton.setColour (juce::TextButton::buttonOnColourId, col::ink);
    modButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    modButton.onClick = [this] { setModShown (modButton.getToggleState()); };
    openButton.onClick = [this] { openVoiceFile(); };
    saveButton.onClick = [this] { saveVoice(); };
    saveAsButton.onClick = [this] { saveVoiceAs(); };
    initButton.onClick = [this] { initVoiceWithConfirm(); };
    undoButton.onClick = [this] { undoOrRedo (false); };
    redoButton.onClick = [this] { undoOrRedo (true); };
    randomButton.onClick = [this] { proc.randomise(); };
    panicButton.onClick = [this]
    {
        proc.keyboardState.allNotesOff (0);
        proc.panicWanted = true;  // 余韻と、Latch で残したアルペジオも止める
    };
    panicButton.setColour (juce::TextButton::buttonColourId, col::red);
    panicButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    miniKeyboardButton.setColour (juce::TextButton::buttonOnColourId, col::ink);
    miniKeyboardButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    miniKeyboardButton.setToggleState (proc.miniKeyboardShown.load(), juce::dontSendNotification);
    miniKeyboardButton.onClick = [this] { setMiniKeyboardShown (! proc.miniKeyboardShown.load()); };
    miniScopeButton.setColour (juce::TextButton::buttonOnColourId, col::ink);
    miniScopeButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    miniScopeButton.setToggleState (proc.miniScopeShown.load(), juce::dontSendNotification);
    miniScopeButton.onClick = [this] { setMiniScopeShown (! proc.miniScopeShown.load()); };
    filterBypassButton.setColour (juce::TextButton::buttonOnColourId, col::red);
    filterBypassButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    filterBypassButton.onClick = [this]
    {
        proc.filterBypass = ! proc.filterBypass.load();
        updateEffectDimming();
    };
    for (auto* b : { &filterBypassButton, &libraryButton, &openButton, &saveButton, &saveAsButton, &initButton, &undoButton, &redoButton, &randomButton, &panicButton, &miniKeyboardButton, &miniScopeButton, &scopeButton, &arpButton, &fxButton, &modButton, &aboutButton })
    {
        b->setWantsKeyboardFocus (false);
        content.addAndMakeVisible (*b);
    }
    content.addChildComponent (miniScope);
    content.addChildComponent (scopePage);
    content.addChildComponent (arpPage);
    content.addChildComponent (fxFlow);
    content.addChildComponent (touchMeter);
    scopePage.setView3D (proc.scope3D.load());
    scopePage.onViewChanged = [this] (bool on) { proc.scope3D = on; };
    miniScope.setVisible (proc.miniScopeShown.load());

    // Save As
    saveDialog.onSave = [this] (const VoiceFile::Info& info, const juce::File& file)
    {
        juce::String message;
        const bool ok = proc.saveVoice (file, info, message);
        setStatus (message);
        if (ok && library.isVisible())
            library.rescan();
        if (ok)
        {
            afterSaveCancel = nullptr;
            if (auto f = std::exchange (afterSave, nullptr))
                f();
        }
        return ok;
    };
    saveDialog.onCancel = [this]
    {
        afterSave = nullptr;  // 確認から開いた場合は、その先もやめる
        if (auto f = std::exchange (afterSaveCancel, nullptr))
            f();
    };

    // 編集中の音色を手放す前の確認
    confirmDialog.onDiscard = [this]
    {
        pendingCancel = nullptr;
        if (auto f = std::exchange (pendingAction, nullptr))
            f();
    };
    confirmDialog.onCancel = [this]
    {
        pendingAction = nullptr;
        if (auto f = std::exchange (pendingCancel, nullptr))
            f();
    };
    confirmDialog.onSave = [this]
    {
        auto action = std::exchange (pendingAction, nullptr);
        auto cancelled = std::exchange (pendingCancel, nullptr);
        saveThen (std::move (action), std::move (cancelled));
    };

    // Library のページ
    library.getCurrentFile = [this] { return proc.getVoiceFile(); };
    library.getCurrentInfo = [this] { return proc.getVoiceInfo(); };
    library.isCurrentModified = [this] { return proc.isVoiceModified(); };
    library.onChoose = [this] (const juce::File& f)
    {
        chooseLibraryVoice (f);
        // 検索欄に残ったキー入力を鍵盤へ移して、選んだ音色をすぐ弾けるように（上下キーで次の音色へも進める）
        if (isShowing() && ! dialogShowing() && juce::ModalComponentManager::getInstance()->getNumModalComponents() == 0)
            keyboard.grabKeyboardFocus();
    };
    library.onConfirmDiscard = [this] { loadLibraryVoice (pendingLoad); };
    library.onConfirmCancel = [this]
    {
        library.hideConfirm();
        library.selectCurrent();
    };
    library.onConfirmSave = [this]
    {
        saveThen ([this]
        {
            loadLibraryVoice (pendingLoad);
            library.rescan();  // 保存した音色を一覧へ反映
        }, library.onConfirmCancel);
    };
    library.onStatus = [this] (const juce::String& s) { setStatus (s); };
    auto& organizer = library.getOrganizer();
    organizer.getCurrentFile = [this] { return proc.getVoiceFile(); };
    organizer.onCurrentChanged = [this] (const juce::File& f, const VoiceFile::Info* info) { proc.relinkVoice (f, info); };
    organizer.onLoad = [this] (const juce::File& f) { openVoiceWithConfirm (f); };
    content.addChildComponent (library);
    content.addChildComponent (saveDialog);
    content.addChildComponent (confirmDialog);
    aboutButton.onClick = [this] { aboutDialog.setBounds (content.getLocalBounds()); aboutDialog.open(); };
    content.addAndMakeVisible (languageSwitch);
    content.addChildComponent (aboutDialog);

    keyboard.setAvailableRange (24, 108);  // C1〜C8（7 オクターブ）を窓の幅いっぱいに
    keyboard.setLowestVisibleKey (24);
    keyboard.setOctaveForMiddleC (4);  // ノート 60 を C4 と表示（BZ-16 と同じ）
    keyboard.setScrollButtonsVisible (false);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, col::red.withAlpha (0.6f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, col::red.withAlpha (0.15f));
    content.addAndMakeVisible (keyboard);

    // PC キーボードの Z で鳴る音（AD-6 と同じく鍵盤の左に）
    pcKeyLabel.setText ("PC Key", juce::dontSendNotification);
    pcKeyLabel.setColour (juce::Label::textColourId, col::mute);
    pcKeyLabel.setFont (uiFont (12.0f));
    pcKeyLabel.setJustificationType (juce::Justification::centred);
    content.addAndMakeVisible (pcKeyLabel);
    for (int oct = PlayKeyboard::kMinOctave; oct <= PlayKeyboard::kMaxOctave; ++oct)
        pcKeyBox.addItem ("Z = C" + juce::String (oct - 1), oct);  // ノート 60 は C4
    pcKeyBox.onChange = [this] { setPcKeyOctave (pcKeyBox.getSelectedId()); };
    content.addAndMakeVisible (pcKeyBox);
    setPcKeyOctave (proc.pcKeyOctave.load());

    // 画面の拡大率（Panic の右）
    for (const int pct : { 75, 100, 125, 150, 200 })
        scaleBox.addItem (juce::String (pct) + "%", pct);
    scaleBox.onChange = [this]
    {
        if (const int pct = scaleBox.getSelectedId(); pct > 0)
            setUiScale ((float) pct / 100.0f);
    };
    content.addAndMakeVisible (scaleBox);

    // 基準ピッチ（拡大率と発音中のボイスの右）。選ぶか、数を打ち込む
    for (const int hz : { 415, 432, 440, 441, 442, 443, 444 })
        tuneBox.addItem ("A = " + juce::String (hz) + " Hz", hz);
    tuneBox.setEditableText (true);
    tuneBox.onChange = [this]
    {
        const auto t = tuneBox.getText().fromLastOccurrenceOf ("=", false, false).trim();
        if (const float hz = t.getFloatValue(); hz > 0.0f)
            proc.setTuning (hz);
        refreshTuneBox();  // 読めない字や範囲の外は、使う値に書き直す
        focusKeyboard();
    };
    content.addAndMakeVisible (tuneBox);
    refreshTuneBox();

    // 部品は look が届く前に作られたので、値の表示（スライダーの文字の箱）を look で作り直す
    content.sendLookAndFeelChange();
    // 選択の欄はキー入力を受けない（← → や文字のキーは、選んだあとも鍵盤へ）。look が届くたびに JUCE が戻すので、その後で
    const std::function<void (juce::Component&)> keepKeysOff = [&keepKeysOff] (juce::Component& parent)
    {
        for (auto* c : parent.getChildren())
        {
            if (auto* box = dynamic_cast<juce::ComboBox*> (c); box != nullptr && ! box->isTextEditable())
                box->setWantsKeyboardFocus (false);
            keepKeysOff (*c);
        }
    };
    keepKeysOff (content);
    addMouseListener (&clickFocus, true);

    updateSize();
    refreshScaleBox();
    setLibraryShown (proc.libraryShown.load());
    if (proc.scopeShown.load())
        setScopeShown (true);
    if (proc.arpShown.load())
        setArpShown (true);
    if (proc.fxShown.load())
        setFxShown (true);
    if (proc.modShown.load())
        setModShown (true);
    updateEffectDimming();
    applyLanguage();
    startTimerHz (20);
}

// 説明と知らせを今の言語に入れ直す（最初と、切り替えたとき）。つまみ・ボタン・ページの名前は、DAW に出る名前やマニュアルとそろえて英語のまま
void DF8Editor::applyLanguage()
{
    using Lang::tr;
    shownLangVersion = Lang::version();
    libraryButton.setTooltip (tr ("音色を探す・読み込む・整理する", "Browse, load and organize voice files"));
    scopeButton.setTooltip (tr ("波形とスペクトルを大きく表示（2D、または過去 3 秒の 3D）", "Show the waveform and spectrum large, in 2D or 3D (the last 3 seconds)"));
    arpButton.setTooltip (tr ("アルペジエーターの設定（入れている間は字が赤くなる）", "Edit the arpeggiator (the text turns red while it is on)"));
    modButton.setTooltip (tr ("変調の設定: 2 つの LFO、アフタータッチ、Poly Mod", "Edit the modulation: both LFOs, aftertouch and Poly Mod"));
    fxButton.setTooltip (tr ("エフェクトの設定: ドライブ、EQ、フェイザー、コーラス、ディレイ、リバーブ", "Edit the effects: signal flow, drive, EQ, phaser, chorus, delay and reverb"));
    openButton.setTooltip (tr ("音色ファイル（.df8）を開く", "Open a voice file (.df8)"));
    saveButton.setTooltip (tr ("開いている音色ファイルに上書き保存", "Save the voice to its file"));
    saveAsButton.setTooltip (tr ("名前・バンク・カテゴリー・タグを付けて保存", "Save the voice under a new name, bank, category and tags"));
    initButton.setTooltip (tr ("全部のつまみを初期値に戻す", "Reset every parameter to its default"));
    undoButton.setTooltip (tr ("元に戻す（Ctrl+Z）", "Undo (Ctrl+Z)"));
    redoButton.setTooltip (tr ("やり直す（Ctrl+Y）", "Redo (Ctrl+Y)"));
    randomButton.setTooltip (tr ("偶然の音色を作る", "Make a random voice"));
    filterBypassButton.setTooltip (tr ("フィルターを一時的に外して聴く（確認用。音色には保存しません）。Drive はそのまま効く",
                                       "Listen without the filter for a moment, to check what it does (not saved with the voice). Drive still works"));
    panicButton.setTooltip (tr ("鳴っている音と余韻を、すぐに全部止める", "Stop every note and effect tail at once"));
    miniKeyboardButton.setTooltip (tr ("画面の下に鍵盤を表示（隠しても PC キーボードで弾けます）", "Show the keyboard at the bottom (the PC keyboard plays even when it is hidden)"));
    miniScopeButton.setTooltip (tr ("画面の下に波形とスペクトルをいつも表示", "Always show the waveform and spectrum at the bottom"));
    scaleBox.setTooltip (tr ("画面の大きさ（右下の角のドラッグでも変えられます）", "Window size (you can also drag the bottom-right corner)"));
    aboutButton.setTooltip (tr ("版・ライセンス・音色のフォルダー", "Version, license and voice folder"));
    tuneBox.setTooltip (tr ("基準の高さ: A4 の周波数（400〜480 Hz）。選ぶか、数字を打ち込む。音色ではなくプロジェクトに保存",
                            "Tuning: the frequency of A4 (400 to 480 Hz). Choose one or type it. Saved with the project, not with the voice"));
    pcKeyBox.setTooltip (tr ("PC キーボードの Z のキーで鳴る音（← → キーでも 1 オクターブずつ変えられます）",
                             "Note played by the Z key on the PC keyboard (the Left / Right arrow keys also move it by an octave)"));
    for (auto& c : controls)
        (c->choice ? static_cast<juce::SettableTooltipClient&> (*c->combo) : *c->slider).setTooltip (ParamHelp::text (c->index));
    arpPage.applyLanguage();
    library.applyLanguage();
    miniScope.applyLanguage();
    scopePage.applyLanguage();
    aboutDialog.applyLanguage();
    updateVoiceLabel();
    content.repaint();
    languageSwitch.repaint();
    fxFlow.repaint();
}

// キー入力を鍵盤に向ける（PC キーボードで弾けるように）。文字を打っている間や、確認・保存の画面では動かさない
void DF8Editor::focusKeyboard()
{
    if (isShowing() && ! dialogShowing() && ! keyboard.hasKeyboardFocus (false)
        && juce::ModalComponentManager::getInstance()->getNumModalComponents() == 0
        && dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) == nullptr)
        keyboard.grabKeyboardFocus();
}

// 単体アプリでは、起動した直後からクリックなしで弾けるように、だれもキー入力を持っていなければ鍵盤へ渡す。
// DAW の中では、開いただけで DAW のキー操作を奪わないように何もしない（クリックで渡す）
void DF8Editor::focusKeyboardIfUnclaimed()
{
    if (proc.wrapperType != juce::AudioProcessor::wrapperType_Standalone)
        return;
    auto* peer = getPeer();
    if (peer == nullptr || ! peer->isFocused())  // ほかの窓を使っている間は待つ
        return;
    if (auto* focused = juce::Component::getCurrentlyFocusedComponent(); focused == nullptr || focused == this || focused->isParentOf (this))
        focusKeyboard();
}

// 画面のどこかをクリックしたら、キー入力を鍵盤へ（AD-6 と同じ）。文字の入力欄は除く
void DF8Editor::ClickFocus::mouseDown (const juce::MouseEvent& e)
{
    if (auto* c = e.eventComponent; c != nullptr && dynamic_cast<juce::TextEditor*> (c) == nullptr && c->findParentComponentOfClass<juce::TextEditor>() == nullptr)
        editor.focusKeyboard();
}

void DF8Editor::setPcKeyOctave (int octave)
{
    keyboard.setPcOctave (octave);
    proc.pcKeyOctave = keyboard.getPcOctave();
    pcKeyBox.setSelectedId (keyboard.getPcOctave(), juce::dontSendNotification);
}

DF8Editor::~DF8Editor()
{
    proc.filterBypass = false;  // 画面がないと、外したままなのに気づけない
    if (std::abs (uiScale - savedScale) > 0.0005f)  // 変えてすぐ閉じたときも覚える
        AppSettings::setValue ("uiScale", juce::roundToInt (uiScale * 1000.0f) / 1000.0);
    removeMouseListener (&clickFocus);
    setLookAndFeel (nullptr);
}

// ウィンドウのある画面（まだ画面に出ていなければメイン画面）。2 つの画面にまたがるときは、重なりの大きい方
const juce::Displays::Display* DF8Editor::currentDisplay() const
{
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    if (getPeer() != nullptr)
        if (const auto* d = displays.getDisplayForRect (getScreenBounds()))
            return d;
    return displays.getPrimaryDisplay();
}

float DF8Editor::maxScale() const
{
    float m = kMaxScale;
    if (const auto* d = currentDisplay())
        m = juce::jmin (m, d->userBounds.getWidth() / (float) kWidth, d->userBounds.getHeight() / (float) baseHeight());
    return juce::jmax (kMinScale, m);
}

void DF8Editor::setUiScale (float scale)
{
    uiScale = juce::jlimit (kMinScale, maxScale(), scale);
    updateSize();
    refreshScaleBox();
}

void DF8Editor::refreshScaleBox()
{
    const int pct = juce::roundToInt (uiScale * 100.0f);
    for (int i = 0; i < scaleBox.getNumItems(); ++i)
        scaleBox.setItemEnabled (scaleBox.getItemId (i), (float) scaleBox.getItemId (i) / 100.0f <= maxScale() + 0.001f);
    if (scaleBox.indexOfItemId (pct) >= 0)
        scaleBox.setSelectedId (pct, juce::dontSendNotification);
    else
        scaleBox.setText (juce::String (pct) + "%", juce::dontSendNotification);  // 角のドラッグで決めた半端な大きさ
}

void DF8Editor::refreshTuneBox()
{
    const float hz = proc.getTuning();
    shownTuning = hz;
    // 半端な値は小数で（0 は落とす）
    auto n = juce::String (hz, 2);
    while (n.endsWithChar ('0')) n = n.dropLastCharacters (1);
    if (n.endsWithChar ('.')) n = n.dropLastCharacters (1);
    tuneBox.setText ("A = " + n + " Hz", juce::dontSendNotification);
    miniScope.setTuning (hz);  // スペクトルに出す音名も合わせる
    scopePage.setTuning (hz);
}

void DF8Editor::updateSize()
{
    // 制限を変える途中で一時的に違う大きさになっても、拡大率は変えない
    const float target = uiScale;
    const juce::ScopedValueSetter<bool> busy (settingSize, true);
    const float maxS = juce::jmax (target, maxScale());
    const int h = baseHeight();
    setResizeLimits (juce::roundToInt (kWidth * kMinScale), juce::roundToInt (h * kMinScale),
                     juce::roundToInt (kWidth * maxS), juce::roundToInt (h * maxS));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) kWidth / (double) h);
    uiScale = target;
    setSize (juce::roundToInt (kWidth * target), juce::roundToInt (h * target));
    resized();
}

void DF8Editor::timerCallback()
{
    if (shownLangVersion != Lang::version())  // JA / EN（同じ DAW の中のほかの DF-8 で切り替えたときも）
        applyLanguage();
    focusKeyboardIfUnclaimed();
    if (proc.pcKeyOctave.load() != keyboard.getPcOctave())  // プロジェクトを読み込んだとき
        setPcKeyOctave (proc.pcKeyOctave.load());
    bool changed = false;
    for (int i = 0; i < df8::Engine::N; ++i)
    {
        const int s = proc.voiceStates[i].load (std::memory_order_relaxed);
        if (s != lastStates[i]) { lastStates[i] = s; changed = true; }
    }
    if (changed) content.repaint (ledArea);

    // 拡大率は、変わってから 1 秒ほど落ち着いたら settings.json に覚える（ドラッグ中に何度も書かない）
    if (std::abs (uiScale - savedScale) > 0.0005f)
    {
        if (++scaleSaveTicks >= 20)
        {
            AppSettings::setValue ("uiScale", juce::roundToInt (uiScale * 1000.0f) / 1000.0);
            savedScale = uiScale;
            scaleSaveTicks = 0;
            refreshScaleBox();
        }
    }
    else
        scaleSaveTicks = 0;

    if (proc.miniKeyboardShown.load() != miniKeyboardButton.getToggleState())  // プロジェクトを読み込んだとき
        setMiniKeyboardShown (proc.miniKeyboardShown.load());
    if (proc.miniScopeShown.load() != miniScopeButton.getToggleState())
        setMiniScopeShown (proc.miniScopeShown.load());
    if (proc.scope3D.load() != scopePage.isView3D())  // プロジェクトを読み込んだとき
        scopePage.setView3D (proc.scope3D.load());

    // Arp のボタン: アルペジエーターを入れている間は字を赤く（ページを閉じていても分かるように）
    if (const bool arpOn = proc.apvts.getRawParameterValue ("arpOn")->load() > 0.5f; arpOn != shownArpOn)
    {
        shownArpOn = arpOn;
        arpButton.setColour (juce::TextButton::textColourOffId, arpOn ? col::red : col::ink);
        arpButton.setColour (juce::TextButton::buttonOnColourId, arpOn ? col::red : col::ink);
    }

    updateEffectDimming();
    if (touchMeter.isVisible())
        touchMeter.set (proc.touchShown.load (std::memory_order_relaxed));
    if (proc.getTuning() != shownTuning)  // プロジェクトを読み込んだとき
        refreshTuneBox();

    // 音色名と「*」（読み込み・保存・編集・元に戻す、DAW のプログラムの切り替えで変わる）
    if (proc.getVoiceVersion() != shownVoiceVersion || proc.isVoiceModified() != shownVoiceModified)
        updateVoiceLabel();
    if (proc.getHistoryVersion() != shownHistoryVersion)
    {
        shownHistoryVersion = proc.getHistoryVersion();
        undoButton.setEnabled (proc.canUndo());
        redoButton.setEnabled (proc.canRedo());
    }
    // 知らせ（保存しました、など）は 6 秒ほどで消す
    if (statusTicks > 0 && --statusTicks == 0)
    {
        statusText.clear();
        content.repaint (statusArea);
    }
}

void DF8Editor::setStatus (const juce::String& text)
{
    statusText = text;
    statusTicks = 120;
    content.repaint (statusArea);
}

void DF8Editor::updateVoiceLabel()
{
    const auto info = proc.getVoiceInfo();
    shownVoiceVersion = proc.getVoiceVersion();
    shownVoiceModified = proc.isVoiceModified();
    if (library.isVisible())
        library.repaint();  // ▶ の位置と、今の音色の情報
    auto text = info.name.isEmpty() ? juce::String ("Untitled") : info.name;
    if (shownVoiceModified)
        text << " *";
    if (info.category.isNotEmpty())
        text << "   [" << info.category << "]";
    voiceNameLabel.setText (text, juce::dontSendNotification);

    const auto file = proc.getVoiceFile();
    juce::String tip = file != juce::File() ? file.getFullPathName() : Lang::tr ("まだファイルに保存していない音色", "Voice not saved to a file");
    if (! info.tags.isEmpty())
        tip << "\n" << Lang::tr ("タグ: ", "Tags: ") << info.tags.joinIntoString (", ");
    if (shownVoiceModified)
        tip << "\n" << Lang::tr ("* = 読み込みや保存のあとに変更した", "* = edited since loaded or saved");
    tip << "\n" << Lang::tr ("クリックで Library のページを開く・閉じる", "Click to show or hide the Library");
    voiceNameLabel.setTooltip (tip);
}

//==============================================================================
// 音色ファイル（AD-6 と同じ流れ）
// ページはどれか 1 つ
void DF8Editor::closePagesExcept (juce::Component* keep)
{
    if (keep != &library && library.isVisible()) setLibraryShown (false);
    if (keep != &scopePage && scopePage.isVisible()) setScopeShown (false);
    if (keep != &arpPage && arpPage.isVisible()) setArpShown (false);
    if (keep != &fxFlow && fxFlow.isVisible()) setFxShown (false);
    if (keep != &touchMeter && touchMeter.isVisible()) setModShown (false);
}

void DF8Editor::setLibraryShown (bool shown)
{
    if (shown)
        closePagesExcept (&library);
    proc.libraryShown = shown;
    libraryButton.setToggleState (shown, juce::dontSendNotification);
    if (! shown)
        library.hideConfirm();
    library.setVisible (shown);
    updatePageCover();
}

void DF8Editor::setScopeShown (bool shown)
{
    if (shown)
        closePagesExcept (&scopePage);
    proc.scopeShown = shown;
    scopeButton.setToggleState (shown, juce::dontSendNotification);
    scopePage.setVisible (shown);
    miniScope.setVisible (proc.miniScopeShown.load() && ! shown);  // Scope のページでは隠し、その帯もページに使う
    miniScopeButton.setEnabled (! shown);
    layoutContent();
    updatePageCover();
}

void DF8Editor::setArpShown (bool shown)
{
    if (shown)
        closePagesExcept (&arpPage);
    proc.arpShown = shown;
    arpButton.setToggleState (shown, juce::dontSendNotification);
    arpPage.setVisible (shown);
    updatePageCover();
}

void DF8Editor::setFxShown (bool shown)
{
    if (shown)
        closePagesExcept (&fxFlow);
    proc.fxShown = shown;
    fxButton.setToggleState (shown, juce::dontSendNotification);
    fxFlow.setVisible (shown);
    updatePageCover();
}

void DF8Editor::setModShown (bool shown)
{
    if (shown)
        closePagesExcept (&touchMeter);
    proc.modShown = shown;
    modButton.setToggleState (shown, juce::dontSendNotification);
    touchMeter.setVisible (shown);
    updatePageCover();
}

void DF8Editor::TouchMeter::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (col::mute);
    g.setFont (uiFont (12.0f));
    g.drawText ("Now", b.removeFromLeft (30.0f), juce::Justification::centredLeft);
    b = b.withSizeKeepingCentre (b.getWidth(), 6.0f);
    g.setColour (col::line);
    g.fillRoundedRectangle (b, 3.0f);
    g.setColour (col::red);
    if (level > 0.0f) g.fillRoundedRectangle (b.withWidth (juce::jmax (6.0f, b.getWidth() * level)), 3.0f);
}

// 切ったエフェクトのつまみは薄く（いつもの段と FX のページの両方）。Sync を選んでいる間は Time も
void DF8Editor::updateEffectDimming()
{
    auto on = [this] (int index) { return proc.apvts.getRawParameterValue (paramDefs()[(size_t) index].id)->load() > 0.5f; };
    const bool drive = on (pid::fxDrv), chorus = on (pid::fxCho), delay = on (pid::fxDly), reverb = on (pid::fxRev);
    const bool eqOn = on (pid::fxEq), phaser = on (pid::fxPha);
    const bool keyed = on (pid::o2k);  // Osc B: 鍵を追うときは Freq が、固定のときは Octave・Semi・Fine が効かない
    const bool synced = on (pid::dsy), phaserSynced = on (pid::phS);
    const bool filterOn = ! proc.filterBypass.load();  // 外している間も Drive は効く
    filterBypassButton.setToggleState (! filterOn, juce::dontSendNotification);
    for (auto& c : controls)
    {
        bool active = true;
        switch (c->index)
        {
            case pid::lr: active = ! on (pid::lsy); break;   // 拍に合わせている間は Rate が効かない
            case pid::l2r: active = ! on (pid::l2s); break;
            case pid::stk: active = ! on (pid::vm); break;   // Poly だけ
            case pid::ft: case pid::fsm: case pid::fc: case pid::fr: case pid::fenv: case pid::fkey: case pid::fvel: case pid::fmo: case pid::hpf:
                active = filterOn; break;
            case pid::o2hz: active = ! keyed; break;
            case pid::o2o: case pid::o2s: case pid::o2f: active = keyed; break;
            case pid::drv: case pid::drt: case pid::drn: active = drive; break;
            case pid::cho: active = chorus; break;
            case pid::chR: case pid::chD: case pid::chM: active = chorus && proc.apvts.getRawParameterValue ("cho")->load() > 0.5f; break;
            case pid::dt:  active = delay && ! synced; break;
            case pid::dmd: case pid::dsy: case pid::dfb: case pid::dhc: case pid::dlc: case pid::dwo: case pid::dmx: active = delay; break;
            case pid::rvt: case pid::rvp: case pid::rvd: case pid::rvn: case pid::rvl: case pid::rvm: active = reverb; break;
            case pid::eqLo: case pid::eqMid: case pid::eqMf: case pid::eqHi: active = eqOn; break;
            case pid::phR: active = phaser && ! phaserSynced; break;
            case pid::phSt: case pid::phS: case pid::phD: case pid::phF: case pid::phM: active = phaser; break;
            default: continue;
        }
        const float alpha = active ? 1.0f : 0.4f;
        auto& comp = c->choice ? static_cast<juce::Component&> (*c->combo) : *c->slider;
        comp.setAlpha (alpha);
        c->label->setAlpha (alpha);
    }
}

void DF8Editor::updatePageCover()
{
    const int covered = scopePage.isVisible() ? kMainSections : pageCoversTop() ? kLibrarySections : 0;
    for (auto& c : controls)
    {
        const bool visible = sections[(size_t) c->section].page > 0 ? isPageShown (sections[(size_t) c->section].page) : c->section >= covered;
        (c->choice ? static_cast<juce::Component&> (*c->combo) : *c->slider).setVisible (visible);
        c->label->setVisible (visible);
    }
    filterBypassButton.setVisible (kFilterSection >= covered);
    content.repaint();
}

// 鍵盤を隠しても、窓の外に置いてキー入力を受け続ける（PC キーボードで弾けるように）。窓の高さも変える
void DF8Editor::setMiniKeyboardShown (bool shown)
{
    proc.miniKeyboardShown = shown;
    miniKeyboardButton.setToggleState (shown, juce::dontSendNotification);
    updateSize();
    refreshScaleBox();
    if (isShowing() && ! dialogShowing())
        keyboard.grabKeyboardFocus();
}

void DF8Editor::setMiniScopeShown (bool shown)
{
    proc.miniScopeShown = shown;
    miniScopeButton.setToggleState (shown, juce::dontSendNotification);
    miniScope.setVisible (shown && ! scopePage.isVisible());
    updateSize();
    refreshScaleBox();
}

void DF8Editor::saveVoice()
{
    const auto file = proc.getVoiceFile();
    // Factory の音色は更新で上書きされるので、そのまま上書きせず Save As を開く（Factory だと知らせる）
    if (file == juce::File() || ! file.getParentDirectory().isDirectory() || FactoryVoices::contains (file))
    {
        saveVoiceAs();
        return;
    }
    juce::String message;
    proc.saveVoice (file, proc.getVoiceInfo(), message);
    setStatus (message);
    if (library.isVisible())
        library.rescan();
}

void DF8Editor::saveVoiceAs()
{
    saveDialog.setBounds (content.getLocalBounds());
    saveDialog.open (proc.getVoiceInfo(), proc.getVoiceFile());
}

void DF8Editor::openVoiceFile()
{
    auto dir = proc.getVoiceFile().getParentDirectory();
    if (! dir.isDirectory())
        dir = VoiceFile::defaultFolder();
    if (! dir.isDirectory())
        dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    fileChooser = std::make_unique<juce::FileChooser> (Lang::tr ("音色ファイル（.df8）を開く", "Open a voice file (.df8)"), dir, juce::String ("*") + VoiceFile::kExtension);
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (file.existsAsFile())
            openVoiceWithConfirm (file);
    });
}

void DF8Editor::initVoiceWithConfirm()
{
    confirmDiscard (Lang::tr ("保存して Init", "Save, then Init"), Lang::tr ("保存せず Init", "Discard and Init"), [this]
    {
        proc.initVoice();
        if (library.isVisible())
            library.selectCurrent();
    });
}

void DF8Editor::openVoiceWithConfirm (const juce::File& file)
{
    confirmDiscard (Lang::tr ("保存して開く", "Save, then Open"), Lang::tr ("保存せず開く", "Discard and Open"), [this, file]
    {
        juce::String message;
        proc.loadVoice (file, message);
        setStatus (message);
        if (library.isVisible())
            library.rescan();
    });
}

void DF8Editor::confirmDiscard (const juce::String& saveText, const juce::String& discardText,
                                std::function<void()> action, std::function<void()> cancelled)
{
    if (! proc.isVoiceModified())
    {
        action();
        return;
    }
    pendingAction = std::move (action);
    pendingCancel = std::move (cancelled);
    confirmDialog.setBounds (content.getLocalBounds());
    confirmDialog.open (proc.getVoiceInfo().name, saveText, discardText);
}

void DF8Editor::saveThen (std::function<void()> action, std::function<void()> cancelled)
{
    const auto file = proc.getVoiceFile();
    if (file != juce::File() && file.getParentDirectory().isDirectory() && ! FactoryVoices::contains (file))
    {
        juce::String message;
        const bool ok = proc.saveVoice (file, proc.getVoiceInfo(), message);
        setStatus (message);
        if (ok && action)
            action();
        else if (! ok && cancelled)
            cancelled();
        return;
    }
    afterSave = std::move (action);
    afterSaveCancel = std::move (cancelled);
    saveVoiceAs();
}

void DF8Editor::chooseLibraryVoice (const juce::File& file)
{
    if (file == proc.getVoiceFile() && ! proc.isVoiceModified())
        return;
    if (proc.isVoiceModified())
    {
        pendingLoad = file;
        library.showConfirm (proc.getVoiceInfo().name);
        return;
    }
    loadLibraryVoice (file);
}

void DF8Editor::loadLibraryVoice (const juce::File& file)
{
    library.hideConfirm();
    juce::String message;
    const bool ok = proc.loadVoice (file, message);
    setStatus (message);
    // 選択を今の音色に合わせる。一覧を読み直すのは、開けなかったとき（ファイルが動いた・消えた）だけ
    // （全部のファイルを読むので、選ぶたびに読み直すと、音色が多いときに引っかかる）
    if (ok)
        library.selectCurrent();
    else
        library.rescan();
}

void DF8Editor::undoOrRedo (bool redo)
{
    if (dialogShowing())
        return;
    if (redo ? proc.redo() : proc.undo())
        timerCallback();  // 画面をすぐ合わせる
}

bool DF8Editor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && aboutDialog.isVisible())
    {
        aboutDialog.close();
        return true;
    }
    if (key == juce::KeyPress::escapeKey && saveDialog.isVisible())
    {
        saveDialog.cancel();
        return true;
    }
    if (key == juce::KeyPress::escapeKey && confirmDialog.isVisible())
    {
        confirmDialog.cancel();
        return true;
    }
    if (library.isVisible() && ! dialogShowing() && (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey))
    {
        library.moveSelection (key == juce::KeyPress::upKey ? -1 : 1);
        return true;
    }
    // Mini Keyboard が出ているとき: ← → で PC キーボードのオクターブを上下（AD-6 と同じ）
    if ((key.isKeyCode (juce::KeyPress::leftKey) || key.isKeyCode (juce::KeyPress::rightKey)) && ! key.getModifiers().isAnyModifierKeyDown()
        && proc.miniKeyboardShown.load() && ! dialogShowing())
    {
        setPcKeyOctave (proc.pcKeyOctave.load() + (key.isKeyCode (juce::KeyPress::leftKey) ? -1 : 1));
        return true;
    }
    // 元に戻す / やり直し（文字の入力欄にいるときは、そちらが先に受け取る）
    const auto code = juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) key.getKeyCode());
    if (key.getModifiers().isCommandDown() && ! key.getModifiers().isAltDown() && (code == 'Z' || code == 'Y'))
    {
        undoOrRedo (code == 'Y' || key.getModifiers().isShiftDown());
        return true;
    }
    return false;
}

void DF8Editor::mouseDown (const juce::MouseEvent& e)
{
    if (e.eventComponent == &voiceNameLabel && ! dialogShowing())
        setLibraryShown (! library.isVisible());
}

void DF8Editor::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);  // 拡大率で端数が出たときの縁
}

void DF8Editor::paintContent (juce::Graphics& g)
{
    g.fillAll (col::bg);
    g.setColour (col::ink);
    g.setFont (uiFont (34.0f, juce::Font::bold));
    g.drawText ("DF-8", M, M - 4, 190, 40, juce::Justification::centredLeft);
    // 説明の行。知らせ（保存しました、など）があれば、しばらくそれを出す
    g.setFont (uiFont (13.0f));
    if (statusText.isNotEmpty())
    {
        g.setFont (sentenceFont (Lang::isJapanese() ? 12.0f : 13.0f));
        g.setColour (col::ink);
        g.drawFittedText (statusText, statusArea, juce::Justification::topLeft, 2, 0.9f);
    }
    else
    {
        g.setColour (col::mute);
        g.drawText ("8-voice analog modelling polysynth", statusArea.withHeight (18), juce::Justification::centredLeft);
    }

    for (size_t si = 0; si < sections.size(); ++si)
    {
        if (sections[si].page > 0 ? ! isPageShown (sections[si].page)
                            : (pageCoversTop() && si < (size_t) kLibrarySections) || scopePage.isVisible())
            continue;  // ページで覆う / FX のページの段は、開いているときだけ
        const auto& s = sections[si];
        const auto b = s.bounds.toFloat();
        g.setColour (col::mod);
        g.fillRoundedRectangle (b, 10.0f);
        g.setColour (col::line);
        g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);
        g.setColour (col::mute);
        g.setFont (uiFont (12.0f, juce::Font::bold));
        g.drawText (s.title, s.bounds.getX() + 10, s.bounds.getY() + 6, s.bounds.getWidth() - 20, 14, juce::Justification::centredLeft);
    }

    if (scopePage.isVisible())  // Scope のページの地（ほかの欄と同じ形）
    {
        g.setColour (col::mod);
        g.fillRoundedRectangle (scopeArea.toFloat(), 10.0f);
        g.setColour (col::line);
        g.drawRoundedRectangle (scopeArea.toFloat().reduced (0.5f), 10.0f, 1.0f);
    }

    for (int i = 0; i < df8::Engine::N; ++i)
    {
        const auto r = juce::Rectangle<float> ((float) ledArea.getX() + i * 13.0f, (float) ledArea.getY(), 8.0f, 8.0f);
        const int s = lastStates[i];
        g.setColour (s == 2 ? col::red : s == 1 ? juce::Colour (0xffff8b7f) : col::line);
        g.fillEllipse (r);
    }
}

void DF8Editor::resized()
{
    // 角のドラッグや DAW が大きさを変えたときも、幅から拡大率を決め直す
    if (getWidth() > 0 && ! settingSize)
        uiScale = juce::jlimit (kMinScale, kMaxScale, (float) getWidth() / (float) kWidth);
    proc.uiScale = uiScale;
    content.setTransform (juce::AffineTransform::scale (uiScale));
    content.setBounds (0, 0, kWidth, baseHeight());
    layoutContent();
}

void DF8Editor::layoutRows (const std::vector<std::vector<int>>& rows, int y, bool compact)
{
    const int rowH = compact ? kCompactRow : ROW, knobH = compact ? 54 : 70, top = compact ? 18 : 22;
    const int avail = W - 2 * M;
    // メニューはノブより幅を取る（「Ladder 24」などが切れないように）
    // 1段目はメニューが多いので、字の長さに合わせて幅を配分する（「Saw+Pulse」は広く、On / Off は狭く）
    auto weight = [] (int idx)
    {
        switch (idx)
        {
            case pid::o1w: case pid::o2w: case pid::o3w: return 1.85f;
            case pid::o1o: case pid::o2o: case pid::o3o: return 1.35f;
            case pid::o2k: case pid::sync:               return 1.25f;
            case pid::pmF: case pid::pmPW: case pid::pmC: case pid::stk: return 1.25f;
            default: return paramDefs()[(size_t) idx].kind == ParamDef::Choice ? kChoiceWeight : 1.0f;
        }
    };
    for (const auto& row : rows)
    {
        float units = 0.0f;
        for (int si : row)
            for (int idx : sections[(size_t) si].params) units += weight (idx);
        const int ns = (int) row.size();
        const float cw = (float) (avail - GAP * (ns - 1) - 16 * ns) / units;
        float x = (float) M;
        for (int si : row)
        {
            auto& sec = sections[(size_t) si];
            float sw = 16.0f;
            for (int idx : sec.params) sw += weight (idx) * cw;
            const int swi = (int) std::round (sw);
            sec.bounds = { (int) std::round (x), y, swi, rowH };
            float cx = x + 8.0f;
            for (auto* cp : sec.ctrl)
            {
                auto& c = *cp;
                const float wf = weight (c.index) * cw;
                const int ix = (int) std::round (cx), w = (int) std::round (cx + wf) - ix, cy = y + top;
                if (c.choice)
                {
                    const int bw = compact ? w - 6 : juce::jmin (w - 6, 130);  // つまみの少ない段でも広がりすぎないように
                    c.combo->setBounds (ix + (w - bw) / 2, cy + knobH / 2 - 13, bw, 26);
                }
                else c.slider->setBounds (ix, cy, w, knobH);
                c.label->setBounds (ix - 4, cy + knobH, w + 8, 16);
                cx += wf;
            }
            x += (float) swi + GAP;
        }
        y += rowH + GAP;
    }
}

void DF8Editor::layoutContent()
{
    // header: 上の段 = 音色名・Library・Undo / Redo、下の段 = 音色ファイルの操作・Random・Panic・拡大率・発音中のボイス
    statusArea = { M + 2, M + 34, 276, 34 };
    const int y1 = M, y2 = M + 34;
    voiceNameLabel.setBounds (300, y1, 300, 30);
    libraryButton.setBounds (606, y1 + 1, 76, 28);
    scopeButton.setBounds (686, y1 + 1, 62, 28);
    arpButton.setBounds (752, y1 + 1, 54, 28);
    modButton.setBounds (810, y1 + 1, 50, 28);
    fxButton.setBounds (864, y1 + 1, 44, 28);
    undoButton.setBounds (916, y1 + 1, 52, 28);
    redoButton.setBounds (972, y1 + 1, 52, 28);
    // 右端: 画面下の帯の出し入れ（AD-6・BZ-16 と同じく右上に）
    miniScopeButton.setBounds (W - M - 96, y1 + 1, 96, 28);
    miniKeyboardButton.setBounds (W - M - 96 - 6 - 112, y1 + 1, 112, 28);
    int hx = 300;
    for (auto [b, w] : { std::pair<juce::Component*, int> { &openButton, 58 }, { &saveButton, 58 }, { &saveAsButton, 74 }, { &initButton, 50 } })
    {
        b->setBounds (hx, y2, w, 26);
        hx += w + 4;
    }
    hx += 10;
    for (auto [b, w] : { std::pair<juce::Component*, int> { &randomButton, 70 }, { &panicButton, 60 }, { &scaleBox, 72 } })
    {
        b->setBounds (hx, y2, w, 26);
        hx += w + 4;
    }
    ledArea = { hx + 8, y2 + 9, 8 * 13, 8 };
    tuneBox.setBounds (W - M - 124, y2, 124, 26);
    languageSwitch.setBounds (tuneBox.getX() - 10 - 64, y2 + 1, 64, 24);
    aboutButton.setBounds (languageSwitch.getX() - 6 - 60, y2, 60, 26);

    // Library のページ: 上の 3 段の場所。下の段（VOICE・OUTPUT・REVERB と鍵盤）は残して、選んだ音色をすぐ弾けるように
    pageArea = { M, M + HEAD + GAP, W - 2 * M, 3 * ROW + 2 * GAP };
    library.setBounds (pageArea);
    arpPage.setBounds (pageArea);
    // FX のページ: 上の帯にエフェクトのつながり、その下につまみの 3 段
    fxFlow.setBounds (pageArea.withHeight (kFlowH));
    // Scope のページ: つまみの 4 段と、Mini Scope を出しているならその帯まで
    scopeArea = { M, M + HEAD + GAP, W - 2 * M, 4 * ROW + 3 * GAP + (proc.miniScopeShown.load() ? kMiniScopeH : 0) };
    scopePage.setBounds (scopeArea.reduced (10, 6));
    saveDialog.setBounds (content.getLocalBounds());
    confirmDialog.setBounds (content.getLocalBounds());
    aboutDialog.setBounds (content.getLocalBounds());

    // rows of sections（いつもの 4 段）と、FX のページの 3 段（つながりの図の下）
    const int avail = W - 2 * M;
    int y = M + HEAD + GAP;
    layoutRows ({ { 0, 1, 2 }, { 3, 4, 5 }, { 6, 7 }, { 8, 9, 10 } }, y);
    const auto filterArea = sections[(size_t) kFilterSection].bounds;
    filterBypassButton.setBounds (filterArea.getRight() - 10 - 60, filterArea.getY() + 4, 60, 18);
    // FX のページ: つながりの順に DRIVE・EQ・PHASER / CHORUS・DELAY / REVERB
    layoutRows ({ { kMainSections, kMainSections + 1, kMainSections + 2 }, { kMainSections + 3, kMainSections + 4 }, { kMainSections + 5 } },
                y + kFlowH + GAP, true);
    layoutRows ({ { kModSections }, { kModSections + 1 }, { kModSections + 2, kModSections + 3 } }, y);
    {
        const auto t = sections[(size_t) kModSections + 2].bounds;
        touchMeter.setBounds (t.getRight() - 170, t.getY() + 6, 160, 14);
    }
    y += 4 * (ROW + GAP);

    // 下: Mini Scope の帯（波形とスペクトル）と鍵盤の帯（どちらも窓の幅いっぱい）
    if (proc.miniScopeShown.load())
    {
        miniScope.setBounds (M, y, avail, kMiniScopeH - GAP);
        y += kMiniScopeH;
    }
    // 鍵盤を隠したら窓の外に置く（見えないが、キー入力は受ける）
    constexpr int pcKeyW = 84;  // 鍵盤の左: PC キーボードの音域
    const bool keys = proc.miniKeyboardShown.load();
    keyboard.setBounds (M + pcKeyW, keys ? y : baseHeight() + 10, avail - pcKeyW, keys ? kKeyboardH : 1);
    pcKeyLabel.setBounds (M, y + 6, pcKeyW - 8, 18);
    pcKeyBox.setBounds (M, y + 26, pcKeyW - 8, 26);
    pcKeyLabel.setVisible (keys);
    pcKeyBox.setVisible (keys);
    keyboard.setKeyWidth ((float) (avail - pcKeyW) / 50.0f);  // C1〜C8 の白鍵 50 本
}
