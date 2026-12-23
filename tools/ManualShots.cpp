// マニュアルの図（画面の写真）と、パラメーターの一覧を作る。本物の音源を鳴らし、本物の画面を描く。
//   DF8ManualShots <音色を置く空のフォルダー> <出力先: docs/manual>
// - 図は <出力先>/images/*.png、一覧は <出力先>/params.tsv（DAW に出る名前・範囲・初期値）
// - 音色のフォルダーの場所は Save As の図に写る。本物の Documents と settings.json には触れない
#include "PluginEditor.h"
#include "AppSettings.h"
#include "FactoryVoices.h"
#include <iostream>

namespace
{
constexpr double kRate = 48000.0;
constexpr float kScale = 1.5f;  // 拡大しても文字が読めるように

struct Shots
{
    DF8Processor p;
    std::unique_ptr<juce::AudioProcessorEditor> owned;
    DF8Editor& ed;
    juce::File voices, images;
    bool ok = true;

    Shots (const juce::File& v, const juce::File& out)
        : owned (makeEditor()), ed (dynamic_cast<DF8Editor&> (*owned)), voices (v), images (out.getChildFile ("images"))
    {
        images.createDirectory();
        ed.setUiScale (1.0f);
    }
    ~Shots()
    {
        p.editorBeingDeleted (owned.get());
        owned.reset();
    }
    juce::AudioProcessorEditor* makeEditor()
    {
        p.prepareToPlay (kRate, 256);
        return p.createEditorAndMakeActive();
    }

    void load (const juce::String& name)
    {
        juce::String msg;
        if (! p.loadVoice (voices.getChildFile ("Factory").getChildFile (name + ".df8"), msg)) { std::cout << msg << "\n"; ok = false; }
    }
    // 鍵を押して鳴らす（波形・ボイスのランプ・鍵盤・アルペジオの拍が図に出るように）
    void play (std::initializer_list<int> notes, double seconds)
    {
        juce::AudioBuffer<float> buf (2, 256);
        for (int n : notes) p.keyboardState.noteOn (1, n, 0.8f);
        const int blocks = (int) (seconds * kRate / 256.0);
        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer m;
            buf.clear();
            p.processBlock (buf, m);
            if (b % 8 == 7) { ed.refreshForTool(); if (ed.isScopeShown()) ed.getScopePage().refreshForTest(); }
        }
        ed.updateVoiceLabel();
    }
    void stop()
    {
        p.keyboardState.allNotesOff (0);
        p.panicWanted = true;
        play ({}, 0.5);
    }
    void shot (const char* name, juce::Rectangle<int> area = {})
    {
        ed.refreshForTool();
        const auto file = images.getChildFile (juce::String (name) + ".png");
        file.deleteFile();
        auto os = file.createOutputStream();
        ok &= os != nullptr && juce::PNGImageFormat().writeImageToStream (ed.createComponentSnapshot (area.isEmpty() ? ed.getLocalBounds() : area, true, kScale), *os);
        std::cout << file.getFileName() << "\n";
    }
    void save (const char* source, const char* name, const char* category, juce::StringArray tags)
    {
        load (source);
        VoiceFile::Info info;
        info.name = name; info.category = category; info.tags = std::move (tags);
        juce::String msg;
        ok &= p.saveVoice (voices.getChildFile ("My Bank").getChildFile (VoiceFile::fileNameFor (name)), info, msg);
    }
};

// 拍ごとの値（128 個）は、マニュアルの本文で説明する
bool writeParams (DF8Processor& p, const juce::File& file)
{
    juce::String t;
    const auto& defs = paramDefs();
    for (int i = 0; i < pid::arpStep; ++i)
    {
        const auto& d = defs[(size_t) i];
        auto* prm = p.apvts.getParameter (d.id);
        const auto range = d.kind == ParamDef::Choice ? d.choices.joinIntoString (" / ")
                                                      : prm->getText (0.0f, 0) + juce::String::fromUTF8 (" \xe2\x80\x93 ") + prm->getText (1.0f, 0);
        t << d.name << "\t" << range << "\t" << prm->getText (prm->getDefaultValue(), 0) << "\n";
    }
    return file.replaceWithText (t, false, false, "\n");
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 3) { std::cout << "usage: DF8ManualShots <empty voice folder> <docs/manual>\n"; return 1; }
    juce::ScopedJuceInitialiser_GUI juceInit;
    Lang::set (Lang::Id::en, false);  // 画面は英語で（OS の言語に左右されないように）
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const auto voices = cwd.getChildFile (juce::String::fromUTF8 (argv[1])), out = cwd.getChildFile (juce::String::fromUTF8 (argv[2]));
    if (voices.getNumberOfChildFiles (juce::File::findFilesAndDirectories) > 0) { std::cout << "the voice folder is not empty\n"; return 1; }
    voices.createDirectory();
    VoiceFile::folderOverride() = voices;
    AppSettings::fileOverride() = voices.getSiblingFile ("settings.json");

    Shots s (voices, out);  // 画面を作ると、同梱の音色が voices に書き出される
    s.ok &= writeParams (s.p, out.getChildFile ("params.tsv"));
    s.save ("DF Drift Drone", "Evening Pad", "Pad", { "Dark", "Slow Attack" });
    s.save ("DF Ring Tremolo EP", "Rain Keys", "E.Piano", { "Soft", "Warm" });
    s.save ("DF Gravel Bass", "Rough Bass", "Bass", { "Fat", "Hard", "Mono" });

    s.load ("DF SEM Brass");
    s.play ({ 48, 55, 60, 64 }, 1.0);
    s.shot ("main");
    s.stop();

    s.ed.setModShown (true);
    s.load ("DF Touch Brass");
    juce::MidiBuffer touch;  // 鍵を押し込んでいるところ
    touch.addEvent (juce::MidiMessage::channelPressureChange (1, 80), 0);
    juce::AudioBuffer<float> buf (2, 256);
    s.p.processBlock (buf, touch);
    s.play ({ 60, 64, 67 }, 0.8);
    s.shot ("mod");
    s.stop();

    s.ed.setArpShown (true);
    s.load ("DF Arp Seq Bass");
    s.play ({ 36, 39, 43 }, 1.1);
    s.ed.getArpPage().refreshForTest();
    s.shot ("arp");
    s.stop();

    s.ed.setFxShown (true);
    s.load ("DF Phaser Pad");
    s.play ({ 48, 55, 60 }, 1.5);
    s.ed.getFxFlow().refreshForTest();
    s.shot ("fx");
    s.stop();

    s.ed.setScopeShown (true);
    s.p.scope3D = true;
    s.load ("DF Analog Pad");
    s.play ({ 48 }, 3.5);
    s.shot ("scope");
    s.stop();

    s.ed.setLibraryShown (true);
    s.load ("DF Temple Gong");
    s.ed.getLibrary().rescan();
    s.ed.getLibrary().selectCurrent();
    s.play ({ 60 }, 0.3);
    s.shot ("library");
    s.stop();
    s.ed.getLibrary().setOrganizing (true);
    s.shot ("organizer");
    s.ed.getLibrary().setOrganizing (false);

    juce::String msg;
    s.p.loadVoice (voices.getChildFile ("My Bank").getChildFile ("Rain Keys.df8"), msg);
    s.ed.updateVoiceLabel();
    s.ed.setLibraryShown (false);
    s.ed.saveVoiceAs();
    s.shot ("save_as");
    s.ed.getSaveDialog().cancel();
    return s.ok ? 0 : 1;
}
