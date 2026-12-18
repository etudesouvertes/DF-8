#include "PluginEditor.h"

namespace col
{
const juce::Colour bg (0xffd5dbe0), mod (0xffe7ebee), line (0xffb9c1c7), ink (0xff101214),
    mute (0xff4b545b), red (0xffe8251a), knob (0xff1b1d1f), screen (0xff101417);
}

static constexpr int W = 1260, H = 604, M = 14, HEAD = 64, ROW = 118, GAP = 8;

//==============================================================================
AetherLook::AetherLook()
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
}

void AetherLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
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

juce::Label* AetherLook::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (juce::FontOptions (12.5f));
    l->setColour (juce::Label::textColourId, col::mute);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    return l;
}

//==============================================================================
void Scope::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (col::screen);
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawHorizontalLine (getHeight() / 2, 6.0f, b.getWidth() - 6.0f);

    constexpr int S = AetherProcessor::scopeSize, view = 900;
    const int end = proc.scopePos.load (std::memory_order_acquire);
    int startIdx = (end - view - 1024 + S) & (S - 1);
    for (int i = 0; i < 1024; ++i) // trigger on rising zero crossing
    {
        const int a = (startIdx + i) & (S - 1), bIdx = (a + 1) & (S - 1);
        if (proc.scope[a] < 0.0f && proc.scope[bIdx] >= 0.0f) { startIdx = bIdx; break; }
    }
    juce::Path p;
    const float w = b.getWidth() - 12.0f, h = b.getHeight();
    for (int i = 0; i < view; ++i)
    {
        const float xx = 6.0f + w * (float) i / view;
        const float yy = h * 0.5f - juce::jlimit (-1.0f, 1.0f, proc.scope[(startIdx + i) & (S - 1)]) * h * 0.42f;
        if (i == 0) p.startNewSubPath (xx, yy); else p.lineTo (xx, yy);
    }
    g.setColour (juce::Colour (0xffff5a4a));
    g.strokePath (p, juce::PathStrokeType (1.8f));
}

//==============================================================================
AetherEditor::AetherEditor (AetherProcessor& p)
    : AudioProcessorEditor (&p), proc (p), scope (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&look);
    using namespace pid;
    sections = {
        { "OSC A", { o1w, o1o, o1pw, o1l, sub }, {} },
        { "OSC B", { o2w, o2o, o2s, o2f, o2pw, o2l, sync }, {} },
        { "OSC C / NOISE", { o3w, o3o, o3f, o3l, noise }, {} },
        { "FILTER", { ft, fsm, fc, fr, fdr, fenv, fkey, fvel, fmo }, {} },
        { "FILTER ENV", { fa, fd, fs, frl }, {} },
        { "AMP ENV", { aa, ad, as, ar, avel }, {} },
        { "POLY MOD", { pmFe, pmO2, pmF, pmPW, pmC }, {} },
        { "LFO", { lw, lwh, lr, lp, lf, lpw }, {} },
        { "VOICE", { vm, ud, gl, vin, spr, pb }, {} },
        { "OUTPUT", { cho, drv, dt, dfb, dmx, vol }, {} },
    };
    static const char* shortNames[pid::NUM] = {
        "Wave", "Octave", "PW", "Level", "Sub",
        "Wave", "Octave", "Semi", "Fine", "PW", "Level", "Sync A>B",
        "Wave", "Octave", "Fine", "Level", "Noise",
        "Model", "SEM out", "Cutoff", "Reso", "Drive", "Env", "Key", "Vel", "Morph",
        "Attack", "Decay", "Sustain", "Release",
        "Attack", "Decay", "Sustain", "Release", "Vel",
        "Filt env", "Osc B", "> Freq A", "> PW A", "> Filter",
        "Wave", "Depth by", "Rate", "Pitch", "Filter", "PW",
        "Mode", "Detune", "Glide", "Vintage", "Spread", "Bend",
        "Chorus", "Drive", "Delay", "Feedback", "Mix", "Volume" };

    const auto& defs = paramDefs();
    for (auto& sec : sections)
        for (int idx : sec.params)
        {
            auto c = std::make_unique<Control>();
            c->index = idx;
            const auto& d = defs[(size_t) idx];
            c->choice = d.kind == ParamDef::Choice;
            c->label = std::make_unique<juce::Label> ("", shortNames[idx]);
            c->label->setJustificationType (juce::Justification::centred);
            c->label->setFont (juce::FontOptions (13.0f, juce::Font::bold));
            addAndMakeVisible (*c->label);
            if (c->choice)
            {
                c->combo = std::make_unique<juce::ComboBox>();
                c->combo->addItemList (d.choices, 1);
                c->combo->setTooltip (d.name);
                addAndMakeVisible (*c->combo);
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
                c->slider->setTooltip (d.name);
                addAndMakeVisible (*c->slider);
                c->sAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, d.id, *c->slider);
                c->slider->setDoubleClickReturnValue (true, d.def);
            }
            controls.push_back (std::move (c));
        }

    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { if (presetBox.getSelectedId() > 0) proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    randomButton.onClick = [this] { proc.randomise(); };
    panicButton.onClick = [this] { proc.keyboardState.allNotesOff (0); };
    panicButton.setColour (juce::TextButton::buttonColourId, col::red);
    panicButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    addAndMakeVisible (presetBox);
    addAndMakeVisible (randomButton);
    addAndMakeVisible (panicButton);
    addAndMakeVisible (scope);

    keyboard.setAvailableRange (24, 108);
    keyboard.setLowestVisibleKey (36);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, col::red.withAlpha (0.6f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, col::red.withAlpha (0.15f));
    addAndMakeVisible (keyboard);

    setSize (W, H);
    startTimerHz (20);
}

AetherEditor::~AetherEditor() { setLookAndFeel (nullptr); }

void AetherEditor::timerCallback()
{
    bool changed = false;
    for (int i = 0; i < aether::Engine::N; ++i)
    {
        const int s = proc.voiceStates[i].load (std::memory_order_relaxed);
        if (s != lastStates[i]) { lastStates[i] = s; changed = true; }
    }
    if (changed) repaint (ledArea);
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
}

void AetherEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);
    g.setColour (col::ink);
    g.setFont (juce::FontOptions (34.0f, juce::Font::bold));
    g.drawText ("Aether-8", M, M - 4, 190, 40, juce::Justification::centredLeft);
    g.setColour (col::mute);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("8-voice analog modelling polysynth", M + 2, M + 34, 260, 18, juce::Justification::centredLeft);

    for (const auto& s : sections)
    {
        const auto b = s.bounds.toFloat();
        g.setColour (col::mod);
        g.fillRoundedRectangle (b, 10.0f);
        g.setColour (col::line);
        g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);
        g.setColour (col::mute);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (s.title, s.bounds.getX() + 10, s.bounds.getY() + 6, s.bounds.getWidth() - 20, 14, juce::Justification::centredLeft);
    }

    for (int i = 0; i < aether::Engine::N; ++i)
    {
        const auto r = juce::Rectangle<float> ((float) ledArea.getX() + i * 13.0f, (float) ledArea.getY(), 8.0f, 8.0f);
        const int s = lastStates[i];
        g.setColour (s == 2 ? col::red : s == 1 ? juce::Colour (0xffff8b7f) : col::line);
        g.fillEllipse (r);
    }
}

void AetherEditor::resized()
{
    // header
    presetBox.setBounds (300, M + 4, 200, 32);
    randomButton.setBounds (510, M + 4, 84, 32);
    panicButton.setBounds (602, M + 4, 74, 32);
    ledArea = { 300, M + 46, 8 * 13, 8 };
    scope.setBounds (700, M, W - M - 700, HEAD - 6);

    // rows of sections
    const std::vector<std::vector<int>> rows { { 0, 1, 2 }, { 3, 4, 5 }, { 6, 7, 8 }, { 9 } };
    const int avail = W - 2 * M;
    int y = M + HEAD + GAP;
    size_t ci = 0;
    for (size_t r = 0; r < rows.size(); ++r)
    {
        int cells = 0;
        for (int si : rows[r]) cells += (int) sections[(size_t) si].params.size();
        const int ns = (int) rows[r].size();
        const float cw = r == 3 ? 66.0f : (float) (avail - GAP * (ns - 1) - 16 * ns) / (float) cells;
        float x = (float) M;
        for (int si : rows[r])
        {
            auto& sec = sections[(size_t) si];
            const int n = (int) sec.params.size();
            const int sw = (int) std::round (n * cw + 16);
            sec.bounds = { (int) x, y, sw, ROW };
            for (int k = 0; k < n; ++k, ++ci)
            {
                auto& c = *controls[ci];
                const int cx = (int) std::round (x + 8 + k * cw), cy = y + 22, w = (int) cw;
                if (c.choice) c.combo->setBounds (cx + 3, cy + 18, w - 6, 26);
                else c.slider->setBounds (cx, cy, w, 70);
                c.label->setBounds (cx - 4, cy + 70, w + 8, 16);
            }
            x += (float) sw + GAP;
        }
        if (r == 3)
        {
            const int kx = (int) x;
            keyboard.setBounds (kx, y, W - M - kx, ROW);
            keyboard.setKeyWidth ((float) keyboard.getWidth() / 36.0f); // 5 octaves + 1 of white keys
        }
        y += ROW + GAP;
    }
}
