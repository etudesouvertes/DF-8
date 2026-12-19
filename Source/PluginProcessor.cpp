#include "PluginProcessor.h"
#include "PluginEditor.h"

using PD = ParamDef;

const std::array<ParamDef, pid::NUM>& paramDefs()
{
    static const juce::StringArray oct { "32'", "16'", "8'", "4'", "2'" }, offOn { "Off", "On" },
        wav { "Saw", "Pulse", "Tri", "Saw+Pulse" };
    // Order must match pid::Id
    static const std::array<ParamDef, pid::NUM> defs { {
        { "o1w",  "Osc A Wave",      PD::Choice, 0, 3, 0, 1, "", wav },
        { "o1o",  "Osc A Octave",    PD::Choice, 0, 4, 2, 1, "", oct },
        { "o1pw", "Osc A PW",        PD::Lin, .05f, .95f, .5f, 0, "pct", {} },
        { "o1l",  "Osc A Level",     PD::Lin, 0, 1, .8f, 0, "pct", {} },
        { "sub",  "Sub Level",       PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "o2w",  "Osc B Wave",      PD::Choice, 0, 3, 0, 1, "", wav },
        { "o2o",  "Osc B Octave",    PD::Choice, 0, 4, 2, 1, "", oct },
        { "o2s",  "Osc B Semi",      PD::Lin, -12, 12, 0, 1, "st", {} },
        { "o2f",  "Osc B Fine",      PD::Lin, -50, 50, 7, 0, "ct", {} },
        { "o2pw", "Osc B PW",        PD::Lin, .05f, .95f, .5f, 0, "pct", {} },
        { "o2l",  "Osc B Level",     PD::Lin, 0, 1, .6f, 0, "pct", {} },
        { "sync", "Sync A to B",     PD::Choice, 0, 1, 0, 1, "", offOn },
        { "o3w",  "Osc C Wave",      PD::Choice, 0, 3, 0, 1, "", { "Saw", "Pulse", "Tri", "Sine" } },
        { "o3o",  "Osc C Octave",    PD::Choice, 0, 4, 1, 1, "", oct },
        { "o3f",  "Osc C Fine",      PD::Lin, -50, 50, -5, 0, "ct", {} },
        { "o3l",  "Osc C Level",     PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "noise","Noise",           PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "ft",   "Filter Model",    PD::Choice, 0, 3, 0, 1, "", { "Ladder 24", "Ladder 12", "SEM", "SEM>Ladder" } },
        { "fsm",  "SEM Output",      PD::Choice, 0, 1, 0, 1, "", { "Morph", "Band" } },
        { "fc",   "Cutoff",          PD::Exp, 20, 20000, 1400, 0, "hz", {} },
        { "fr",   "Resonance",       PD::Lin, 0, 1, .2f, 0, "pct", {} },
        { "fdr",  "Filter Drive",    PD::Lin, 0, 1, .3f, 0, "pct", {} },
        { "fenv", "Filter Env Amt",  PD::Lin, -1, 1, .4f, 0, "bi", {} },
        { "fkey", "Key Track",       PD::Lin, 0, 1, .5f, 0, "pct", {} },
        { "fvel", "Filter Velocity", PD::Lin, 0, 1, .3f, 0, "pct", {} },
        { "fmo",  "SEM Morph",       PD::Lin, 0, 1, 0, 0, "mo", {} },
        { "fa",   "Filter Attack",   PD::Exp, .001f, 10, .003f, 0, "s", {} },
        { "fd",   "Filter Decay",    PD::Exp, .005f, 10, .45f, 0, "s", {} },
        { "fs",   "Filter Sustain",  PD::Lin, 0, 1, .3f, 0, "pct", {} },
        { "frl",  "Filter Release",  PD::Exp, .005f, 10, .4f, 0, "s", {} },
        { "aa",   "Amp Attack",      PD::Exp, .001f, 10, .003f, 0, "s", {} },
        { "ad",   "Amp Decay",       PD::Exp, .005f, 10, .5f, 0, "s", {} },
        { "as",   "Amp Sustain",     PD::Lin, 0, 1, .8f, 0, "pct", {} },
        { "ar",   "Amp Release",     PD::Exp, .005f, 10, .35f, 0, "s", {} },
        { "avel", "Amp Velocity",    PD::Lin, 0, 1, .5f, 0, "pct", {} },
        { "pmFe", "PolyMod Filt Env",PD::Lin, -1, 1, 0, 0, "bi", {} },
        { "pmO2", "PolyMod Osc B",   PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "pmF",  "PolyMod > Freq A",PD::Choice, 0, 1, 0, 1, "", offOn },
        { "pmPW", "PolyMod > PW A",  PD::Choice, 0, 1, 0, 1, "", offOn },
        { "pmC",  "PolyMod > Filter",PD::Choice, 0, 1, 0, 1, "", offOn },
        { "lw",   "LFO Wave",        PD::Choice, 0, 4, 0, 1, "", { "Tri", "Sine", "Saw", "Square", "S&H" } },
        { "lwh",  "LFO Depth By",    PD::Choice, 0, 1, 0, 1, "", { "Always", "Mod Wheel" } },
        { "lr",   "LFO Rate",        PD::Exp, .05f, 30, 5, 0, "hz", {} },
        { "lp",   "LFO > Pitch",     PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "lf",   "LFO > Filter",    PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "lpw",  "LFO > PW",        PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "vm",   "Voice Mode",      PD::Choice, 0, 2, 0, 1, "", { "Poly", "Unison", "Mono" } },
        { "ud",   "Unison Detune",   PD::Lin, 0, 1, .3f, 0, "pct", {} },
        { "gl",   "Glide",           PD::Sq, 0, 1.5f, 0, 0, "s", {} },
        { "vin",  "Vintage",         PD::Lin, 0, 1, .35f, 0, "pct", {} },
        { "spr",  "Stereo Spread",   PD::Lin, 0, 1, .5f, 0, "pct", {} },
        { "pb",   "Bend Range",      PD::Lin, 1, 12, 2, 1, "st", {} },
        { "cho",  "Chorus",          PD::Choice, 0, 3, 0, 1, "", { "Off", "I", "II", "I+II" } },
        { "drv",  "Output Drive",    PD::Lin, 0, 1, .1f, 0, "pct", {} },
        { "dt",   "Delay Time",      PD::Exp, .02f, 1.5f, .35f, 0, "s", {} },
        { "dfb",  "Delay Feedback",  PD::Lin, 0, .95f, .35f, 0, "pct", {} },
        { "dmx",  "Delay Mix",       PD::Lin, 0, 1, 0, 0, "pct", {} },
        { "vol",  "Volume",          PD::Lin, 0, 1, .7f, 0, "pct", {} },
    } };
    return defs;
}

static juce::String formatValue (const ParamDef& d, float v)
{
    const juce::String u (d.unit);
    if (u == "hz") return v < 1000 ? juce::String (v, v < 10 ? 2 : 0) + " Hz" : juce::String (v / 1000, 1) + " kHz";
    if (u == "s")  return v < 0.001f ? juce::String ("off") : v < 1 ? juce::String (juce::roundToInt (v * 1000)) + " ms" : juce::String (v, 2) + " s";
    if (u == "bi") return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v * 100));
    if (u == "ct") return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " ct";
    if (u == "st") return (v > 0 && d.a < 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " st";
    if (u == "mo") return v < .17f ? "LP" : v < .42f ? "LP/N" : v < .58f ? "Notch" : v < .83f ? "N/HP" : "HP";
    return juce::String (juce::roundToInt (v * 100)) + "%";
}

static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& d : paramDefs())
    {
        const juce::ParameterID id { d.id, 1 };
        if (d.kind == PD::Choice)
        {
            layout.add (std::make_unique<juce::AudioParameterChoice> (id, d.name, d.choices, (int) d.def));
            continue;
        }
        juce::NormalisableRange<float> r;
        if (d.kind == PD::Exp)
            r = juce::NormalisableRange<float> (d.a, d.b,
                [] (float s, float e, float n) { return s * std::pow (e / s, n); },
                [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); });
        else if (d.kind == PD::Sq)
            r = juce::NormalisableRange<float> (d.a, d.b,
                [] (float s, float e, float n) { return s + (e - s) * n * n; },
                [] (float s, float e, float v) { return std::sqrt (juce::jmax (0.0f, (v - s) / (e - s))); });
        else
            r = juce::NormalisableRange<float> (d.a, d.b, d.step);
        const ParamDef* dp = &d;
        layout.add (std::make_unique<juce::AudioParameterFloat> (id, d.name, r, d.def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction ([dp] (float v, int) { return formatValue (*dp, v); })));
    }
    return layout;
}

//==============================================================================
struct Preset { const char* name; std::vector<std::pair<int, float>> v; };

static const std::vector<Preset>& presets()
{
    using namespace pid;
    static const std::vector<Preset> p {
        { "SEM Brass", { {o2f,9},{o1l,.75f},{o2l,.75f},{ft,2},{fr,.3f},{fc,520},{fdr,.45f},{fenv,.5f},{fa,.07f},{fd,.7f},{fs,.5f},{frl,.35f},{aa,.03f},{ad,.8f},{as,.85f},{ar,.3f},{vin,.5f},{spr,.7f},{cho,1},{dmx,.12f},{dt,.32f},{dfb,.3f} } },
        { "Ladder Bass", { {o1o,1},{o1l,.9f},{o2o,1},{o2f,6},{o2l,.8f},{o3w,1},{o3o,0},{o3f,-4},{o3l,.55f},{fc,140},{fr,.38f},{fdr,.55f},{fenv,.5f},{fkey,.4f},{fa,.001f},{fd,.32f},{fs,.12f},{frl,.18f},{aa,.001f},{ad,.6f},{as,.85f},{ar,.09f},{vm,2},{gl,.05f},{vin,.25f} } },
        { "Poly Mod Bell", { {o1w,2},{o2w,2},{o2o,3},{o2s,3},{o2f,14},{o2l,0},{o1l,.9f},{pmO2,.6f},{pmF,1},{pmFe,.25f},{ft,1},{fc,2600},{fr,.12f},{fenv,.35f},{fa,.001f},{fd,1.6f},{fs,0},{frl,1.4f},{aa,.001f},{ad,2.4f},{as,0},{ar,1.8f},{avel,.7f},{cho,2},{dmx,.28f},{dt,.42f},{dfb,.45f},{vin,.3f} } },
        { "Sync Lead", { {o2o,1},{o2l,0},{o1l,.9f},{sync,1},{pmFe,.55f},{pmF,1},{fc,3200},{fr,.28f},{fdr,.5f},{fenv,.15f},{fd,.9f},{fs,.25f},{fa,.001f},{aa,.002f},{as,.9f},{ar,.25f},{vm,2},{gl,.08f},{lw,1},{lr,5.5f},{lp,.18f},{lwh,1},{dmx,.22f},{dt,.38f},{dfb,.38f} } },
        { "Analog Pad", { {o1w,3},{o2f,-9},{o3o,2},{o3f,11},{o3l,.5f},{o2l,.7f},{o1l,.7f},{ft,2},{fmo,.12f},{fc,850},{fr,.32f},{fenv,.25f},{fa,1.4f},{fd,2.2f},{fs,.6f},{frl,2.2f},{aa,.9f},{ad,1.5f},{as,.9f},{ar,2.6f},{lr,.35f},{lf,.12f},{lpw,.35f},{vin,.6f},{spr,.8f},{cho,2},{dmx,.25f},{dt,.55f},{dfb,.5f},{vol,.65f} } },
        { "Unison Monster", { {vm,1},{ud,.45f},{o2o,3},{o2f,5},{o1l,.8f},{o2l,.7f},{sub,.4f},{fc,1500},{fr,.25f},{fdr,.65f},{fenv,.3f},{fd,.5f},{fs,.4f},{aa,.002f},{ad,.5f},{as,1},{ar,.3f},{drv,.35f},{spr,1},{vol,.55f} } },
        { "SEM Notch Funk", { {o1w,1},{o1pw,.3f},{o2o,3},{o2l,.5f},{ft,2},{fmo,.5f},{fr,.55f},{fc,700},{fenv,.6f},{fa,.001f},{fd,.25f},{fs,.05f},{frl,.15f},{aa,.001f},{ad,.4f},{as,.7f},{ar,.15f},{lpw,.25f},{lr,3},{cho,1} } },
        { "Init", {} },
    };
    return p;
}

//==============================================================================
DF8Processor::DF8Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "DF8", makeLayout())
{
    const auto& defs = paramDefs();
    for (int i = 0; i < pid::NUM; ++i)
    {
        raw[(size_t) i] = apvts.getRawParameterValue (defs[(size_t) i].id);
        engine.p[i] = raw[(size_t) i]->load();
    }
    setCurrentProgram (0);
}

bool DF8Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void DF8Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    for (int i = 0; i < pid::NUM; ++i) engine.p[i] = raw[(size_t) i]->load();
    engine.prepare (sampleRate);
    temp.setSize (2, juce::jmax (1, samplesPerBlock));
    keyboardState.reset();
}

void DF8Processor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel()) engine.setBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isSustainPedalOn()) engine.setSustain (true);
    else if (m.isSustainPedalOff()) engine.setSustain (false);
    else if (m.isController() && m.getControllerNumber() == 1) engine.setModWheel ((float) m.getControllerValue() / 127.0f);
    else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.panic();
}

void DF8Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    keyboardState.processNextMidiBuffer (midi, 0, n, true);
    for (int i = 0; i < pid::NUM; ++i) engine.p[i] = raw[(size_t) i]->load();

    if (temp.getNumSamples() < n) temp.setSize (2, n, false, false, true);
    float* L = temp.getWritePointer (0);
    float* R = temp.getWritePointer (1);

    int pos = 0;
    for (const auto meta : midi)
    {
        const int t = juce::jlimit (0, n, meta.samplePosition);
        if (t > pos) { engine.render (L + pos, R + pos, t - pos); pos = t; }
        handleMidi (meta.getMessage());
    }
    if (pos < n) engine.render (L + pos, R + pos, n - pos);

    if (buffer.getNumChannels() >= 2)
    {
        buffer.copyFrom (0, 0, L, n);
        buffer.copyFrom (1, 0, R, n);
        for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    }
    else if (buffer.getNumChannels() == 1)
    {
        buffer.copyFrom (0, 0, L, n, 0.5f);
        buffer.addFrom (0, 0, R, n, 0.5f);
    }

    int w = scopePos.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i) { scope[w] = 0.5f * (L[i] + R[i]); w = (w + 1) & (scopeSize - 1); }
    scopePos.store (w, std::memory_order_release);
    for (int i = 0; i < df8::Engine::N; ++i) voiceStates[i].store (engine.voiceState (i), std::memory_order_relaxed);
}

//==============================================================================
int DF8Processor::getNumPrograms() { return (int) presets().size(); }
const juce::String DF8Processor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, (int) presets().size()) ? juce::String (presets()[(size_t) index].name) : juce::String();
}

void DF8Processor::setParam (int index, float value)
{
    if (auto* p = apvts.getParameter (paramDefs()[(size_t) index].id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void DF8Processor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    float vals[pid::NUM];
    for (int i = 0; i < pid::NUM; ++i) vals[i] = paramDefs()[(size_t) i].def;
    for (const auto& [k, v] : presets()[(size_t) index].v) vals[k] = v;
    for (int i = 0; i < pid::NUM; ++i) setParam (i, vals[i]);
}

void DF8Processor::randomise()
{
    juce::Random r;
    const auto& defs = paramDefs();
    auto f = [&] { return r.nextFloat(); };
    auto norm = [&] (int i, float n) { auto* p = apvts.getParameter (defs[(size_t) i].id); p->setValueNotifyingHost (n); };
    using namespace pid;
    for (int i : { o1w, o2w, o3w, ft, fsm, lw, cho }) norm (i, f());
    for (int i : { o1pw, o2pw, fr, fdr, fkey, fs, as, fmo, vin, spr }) setParam (i, defs[(size_t) i].a + (defs[(size_t) i].b - defs[(size_t) i].a) * f() * .9f);
    setParam (o1o, (float) (1 + r.nextInt (3)));
    setParam (o2o, (float) (1 + r.nextInt (3)));
    setParam (o2s, f() < .5f ? 0.0f : (float) std::array<int, 5> { -5, 3, 5, 7, 12 }[(size_t) r.nextInt (5)]);
    setParam (o2f, f() * 30 - 15);
    setParam (o1l, .5f + f() * .5f); setParam (o2l, f()); setParam (o3l, f() < .5f ? 0 : f() * .6f);
    setParam (sub, f() < .6f ? 0 : f() * .6f); setParam (noise, f() < .8f ? 0 : f() * .3f);
    norm (fc, .25f + f() * .55f); setParam (fenv, f() * 1.4f - .4f);
    norm (fa, f() * .6f); norm (fd, .2f + f() * .6f); norm (frl, .2f + f() * .6f);
    norm (aa, f() < .6f ? 0 : f() * .7f); norm (ad, .3f + f() * .5f); norm (ar, .2f + f() * .6f);
    setParam (pmFe, f() < .6f ? 0 : f() - .5f); setParam (pmO2, f() < .6f ? 0 : f() * .6f);
    setParam (pmF, f() < .4f ? 1.0f : 0.0f); setParam (pmPW, f() < .3f ? 1.0f : 0.0f); setParam (pmC, f() < .3f ? 1.0f : 0.0f);
    setParam (sync, f() < .25f ? 1.0f : 0.0f);
    norm (lr, f() * .7f); setParam (lf, f() < .5f ? 0 : f() * .4f); setParam (lpw, f() < .5f ? 0 : f() * .5f);
    setParam (dmx, f() * .35f); norm (dt, .3f + f() * .6f); setParam (dfb, f() * .6f);
}

void DF8Processor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (uiScale.load() > 0.0f)
        state.setProperty ("uiScale", uiScale.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void DF8Processor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()) || xml->hasTagName ("AETHER"))  // AETHER は旧仮称 Aether-8 のときの保存
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            if (vt.getType() != apvts.state.getType())
            {
                juce::ValueTree renamed (apvts.state.getType());
                renamed.copyPropertiesAndChildrenFrom (vt, nullptr);
                vt = renamed;
            }
            currentProgram = vt.getProperty ("program", 0);
            if (vt.hasProperty ("uiScale"))
                uiScale = (float) vt.getProperty ("uiScale");
            vt.removeProperty ("uiScale", nullptr);
            apvts.replaceState (vt);
        }
}

juce::AudioProcessorEditor* DF8Processor::createEditor() { return new DF8Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DF8Processor(); }
