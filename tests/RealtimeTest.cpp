// processBlock の中でメモリを確保・解放しないことの検査（DF8RealtimeTest）。AD-6 の DiapasonRender --realtime と同じ。
// 確保と解放は、ほかのスレッドのロックを待ったり時間が読めなかったりするので、まれな音切れのもとになる。
// DAW と同じように、音はメッセージスレッドとは別のスレッドで鳴らし、そのあいだメッセージスレッドも動かす。
// 使い方: DF8RealtimeTest [作業フォルダー]（省略すると一時フォルダー）。全部通れば終了コード 0
#include "AllocationWatch.h"
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "FactoryVoices.h"
#include <cstdlib>
#include <functional>
#include <iostream>
#include <thread>

namespace
{
using Midi = juce::MidiMessage;

struct Head final : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (133.0);
        p.setPpqPosition (ppq);
        p.setIsPlaying (true);
        return p;
    }
    double ppq = 0.0;
};

struct Case
{
    juce::String name;
    std::function<void (DF8Processor&)> setup = [] (auto&) {};
    // ブロックごと（音のスレッド。数える範囲の外）
    std::function<void (DF8Processor&, int block, juce::MidiBuffer&, juce::Random&)> each {};
    std::function<void (DF8Processor&, int round)> onMessageThread {};  // 鳴らしている間、くり返し
    std::function<void (DF8Processor&, int block)> inAudio {};          // 音のスレッドで、数える範囲の中（ホストが音の処理の途中で呼ぶもの）
    double seconds = 2.0, sampleRate = 48000.0;
    int block = 256, prepared = 0, channels = 2;  // prepared: prepareToPlay で伝える大きさ（0 なら block と同じ）
    bool playing = false, editor = false, bypass = false;
};

void set (DF8Processor& p, const juce::String& id, float value)
{
    auto* rp = p.apvts.getParameter (id);
    if (rp == nullptr)
    {
        std::cout << "NG  unknown parameter: " << id << "\n";
        std::exit (2);
    }
    rp->setValueNotifyingHost (rp->convertTo0to1 (value));
}

// 和音の弾き直しと、ホイール・ペダル・ベンド・アフタータッチ
void play (DF8Processor&, int b, juce::MidiBuffer& midi, juce::Random& rng)
{
    const auto at = [&rng] { return rng.nextInt (32); };
    if (b % 6 == 0)
        for (int i = 0; i < 4; ++i)
            midi.addEvent (Midi::noteOn (1, 36 + rng.nextInt (48), (juce::uint8) (1 + rng.nextInt (127))), at());
    if (b % 6 == 4)
        for (int n = 36; n < 84; n += 1 + rng.nextInt (3))
            midi.addEvent (Midi::noteOff (1, n), at());
    midi.addEvent (Midi::pitchWheel (1, rng.nextInt (16384)), at());
    midi.addEvent (Midi::controllerEvent (1, 1, rng.nextInt (128)), at());
    midi.addEvent (Midi::channelPressureChange (1, rng.nextInt (128)), at());
    midi.addEvent (Midi::aftertouchChange (1, 36 + rng.nextInt (48), rng.nextInt (128)), at());
    if (b % 25 == 10) midi.addEvent (Midi::controllerEvent (1, 64, 127), 0);
    if (b % 25 == 20) midi.addEvent (Midi::controllerEvent (1, 64, 0), 0);
}

bool run (const Case& c)
{
    const auto owned = std::make_unique<DF8Processor>();
    auto& p = *owned;
    Head head;
    if (c.playing)
        p.setPlayHead (&head);
    p.setPlayConfigDetails (0, c.channels, c.sampleRate, c.prepared > 0 ? c.prepared : c.block);
    p.initVoice();
    c.setup (p);
    p.prepareToPlay (c.sampleRate, c.prepared > 0 ? c.prepared : c.block);
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    if (c.editor)
        editor.reset (p.createEditorAndMakeActive());
    AllocationWatch::pumpMessages();

    AllocationWatch::Record record;
    float peak = 0.0f;
    std::atomic<bool> done { false };
    std::thread audio ([&]
    {
        juce::Random rng (1);
        juce::AudioBuffer<float> buffer (c.channels, c.block);
        const int blocks = (int) (c.seconds * c.sampleRate / c.block);
        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer midi;
            midi.ensureSize (2048);  // JUCE の VST3 と同じ大きさを先に取っておく（画面の鍵盤の音は、このバッファーに足される）
            c.each (p, b, midi, rng);
            {
                const AllocationWatch::Scope watch (record);
                if (c.inAudio)
                    c.inAudio (p, b);
                if (c.bypass && b % 40 >= 20)
                    p.processBlockBypassed (buffer, midi);
                else
                    p.processBlock (buffer, midi);
            }
            peak = juce::jmax (peak, buffer.getMagnitude (0, c.block));
            head.ppq += c.block / c.sampleRate * 133.0 / 60.0;
            if (b % 8 == 0)
                std::this_thread::yield();
        }
        done = true;
    });
    for (int round = 0; ! done; ++round)
    {
        if (c.onMessageThread)
            c.onMessageThread (p, round);
        AllocationWatch::pumpMessages();
        juce::Thread::sleep (1);
    }
    audio.join();
    AllocationWatch::pumpMessages();
    if (editor != nullptr)
        p.editorBeingDeleted (editor.get());
    editor.reset();
    p.setPlayHead (nullptr);

    // 音が出ていなければ、確かめたことにならない
    const bool sounded = peak > 1.0e-3f && std::isfinite (peak), clean = record.allocations == 0 && record.frees == 0;
    std::cout << (clean && sounded ? "OK  " : "NG  ") << c.name << ": " << record.allocations << " allocations, " << record.frees << " frees"
              << (sounded ? "" : "  (no sound)") << "\n";
    for (const auto& line : AllocationWatch::describe (record))
        std::cout << "      " << line << "\n";
    return clean && sounded;
}

// 数える仕組みそのものの検査: malloc・new・realloc・JUCE の配列を見つけ、スコープの外とほかのスレッドは数えない
bool watchWorks()
{
    auto count = [] (const std::function<void()>& work)
    {
        AllocationWatch::Record r;
        {
            const AllocationWatch::Scope watch (r);
            work();
        }
        return std::pair { r.allocations, r.frees };
    };
    void* volatile p = nullptr;
    const bool heap = count ([&] { p = std::malloc (100); std::free (p); }) == std::pair { 1, 1 };
    const bool object = count ([&] { p = ::operator new (100); ::operator delete (p); }) == std::pair { 1, 1 };
    const bool array = count ([&] { juce::HeapBlock<float> h (64); p = h.get(); h.realloc (100000); p = h.get(); }).first >= 2;
    const bool buffer = count ([&] { juce::AudioBuffer<float> b (2, 512); p = b.getWritePointer (0); }).first >= 1;
    const bool nothing = count ([] {}) == std::pair { 0, 0 };
    bool otherThread = false;
    {
        std::atomic<int> step { 0 };
        std::thread other ([&] { while (step == 0) std::this_thread::yield(); void* volatile q = std::malloc (100); std::free (q); step = 2; });
        otherThread = count ([&] { step = 1; while (step != 2) std::this_thread::yield(); }) == std::pair { 0, 0 };
        other.join();
    }
    const bool ok = heap && object && array && buffer && nothing && otherThread;
    std::cout << (ok ? "OK  " : "NG  ") << "the watch itself: malloc " << heap << ", new " << object << ", HeapBlock " << array
              << ", AudioBuffer " << buffer << ", nothing " << nothing << ", other thread " << otherThread << "\n";
    return ok;
}

// 曲の中で弾いたときの音。announced: 伝える大きさ、block: 実際の大きさ
std::vector<float> render (int announced, int block, bool sysEx, bool arp)
{
    const auto owned = std::make_unique<DF8Processor>();
    auto& p = *owned;
    Head head;
    p.setPlayHead (&head);
    p.setPlayConfigDetails (0, 2, 48000.0, announced);
    p.initVoice();
    set (p, "dmx", 0.4f); set (p, "dsy", 6); set (p, "lsy", 5); set (p, "lf", 0.5f);
    set (p, "arpOn", arp ? 1.0f : 0.0f);
    p.prepareToPlay (48000.0, announced);
    static const juce::uint8 data[24] { 0x43 };
    std::vector<float> out;
    juce::AudioBuffer<float> buffer (2, block);
    constexpr int kTotal = 48 * 1024;
    for (int at = 0; at < kTotal; at += block)
    {
        juce::MidiBuffer midi;
        auto add = [&] (const Midi& m, int when) { if (when >= at && when < at + block) midi.addEvent (m, when - at); };
        for (int i = 0; i < 12; ++i)
        {
            add (Midi::noteOn (1, 48 + i * 3, (juce::uint8) 100), i * 3001 + 255);
            add (Midi::noteOff (1, 48 + i * 3), i * 3001 + 2816);
        }
        if (sysEx) midi.addEvent (Midi::createSysExMessage (data, (int) sizeof data), 0);
        p.processBlock (buffer, midi);
        for (int i = 0; i < block; ++i)
            for (int c = 0; c < 2; ++c)
                out.push_back (buffer.getSample (c, i));
        head.ppq = (at + block) / 48000.0 * 133.0 / 60.0;
    }
    p.setPlayHead (nullptr);
    return out;
}

float maxDiff (const std::vector<float>& a, const std::vector<float>& b)
{
    if (a.size() != b.size()) return 1.0f;
    float d = 0.0f;
    for (size_t i = 0; i < a.size(); ++i) d = juce::jmax (d, std::abs (a[i] - b[i]));
    return d;
}

bool sameSound()
{
    bool ok = true;
    for (const bool arp : { false, true })
    {
        const auto small = render (256, 256, false, arp);
        const float peak = std::abs (*std::max_element (small.begin(), small.end()));
        const float big = maxDiff (small, render (256, 1024, false, arp)), sysEx = maxDiff (small, render (256, 256, true, arp));
        const bool good = peak > 0.01f && big < 1.0e-4f && sysEx == 0.0f;
        ok &= good;
        std::cout << (good ? "OK  " : "NG  ") << (arp ? "arpeggio" : "keys") << ": a block 4x larger than announced differs by " << big
                  << ", SysEx by " << sysEx << " (peak " << peak << ")\n";
    }
    return ok;
}

// 音を作る側から頼んだ音色の切り替えが、しばらくするとメッセージスレッドで行われること。プロジェクトを開いたら取り消すこと
bool deferredProgram()
{
    const auto owned = std::make_unique<DF8Processor>();
    auto& p = *owned;
    p.prepareToPlay (48000.0, 256);
    auto wait = [] (const std::function<bool()>& ready)
    {
        for (int i = 0; i < 100 && ! ready(); ++i)
        {
            AllocationWatch::pumpMessages();
            juce::Thread::sleep (10);
        }
        return ready();
    };
    std::thread ([&p] { p.setCurrentProgram (12); }).join();
    const bool later = p.getCurrentProgram() != 12, changed = wait ([&] { return p.getCurrentProgram() == 12; });
    juce::MemoryBlock state;
    p.getStateInformation (state);
    std::thread ([&p] { p.setCurrentProgram (3); }).join();
    p.setStateInformation (state.getData(), (int) state.getSize());
    wait ([] { return false; });
    const bool cancelled = p.getCurrentProgram() == 12;
    const bool ok = later && changed && cancelled;
    std::cout << (ok ? "OK  " : "NG  ") << "program from the audio thread: not at once " << later << ", changed " << changed
              << ", cancelled by a project " << cancelled << "\n";
    return ok;
}

bool allocationTest()
{
    std::vector<Case> cases;
    auto add = [&cases] (Case c) { if (! c.each) c.each = play; cases.push_back (std::move (c)); };
    const auto allFx = [] (DF8Processor& p)
    {
        for (auto* id : { "fxDrv", "fxCho", "fxDly", "fxRev", "fxEq", "fxPha", "cho" }) set (p, id, 1.0f);
        for (auto* id : { "dmx", "rvm", "dwo" }) set (p, id, 0.5f);
    };

    for (const double sr : { 44100.0, 96000.0 })
        for (const int block : { 32, 512 })
            add ({ .name = "poly, " + juce::String (sr, 0) + " Hz, block " + juce::String (block), .sampleRate = sr, .block = block });
    add ({ .name = "mono output", .channels = 1 });
    add ({ .name = "blocks larger than announced", .block = 1024, .prepared = 256 });
    add ({ .name = "blocks larger than announced, bypass", .block = 1024, .prepared = 256, .bypass = true });
    add ({ .name = "poly / unison / mono, stack, glide", .each = [] (auto& p, int b, auto& midi, auto& rng)
           {
               if (b % 30 == 0) { set (p, "vm", (float) (b / 30 % 3)); set (p, "stk", (float) (b / 30 % 4)); set (p, "gl", 0.2f); }
               play (p, b, midi, rng);
           }, .seconds = 4.0 });
    // DAW のオートメーション: 毎ブロック、つまみをでたらめに動かす（音量は残す）
    add ({ .name = "every parameter automated", .each = [] (auto& p, int b, auto& midi, auto& rng)
           {
               const auto& all = p.getParameters();
               for (int i = 0; i < 8; ++i)
                   if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (all[rng.nextInt (all.size())]); rp->getParameterID() != "vol")
                       rp->setValueNotifyingHost (rng.nextFloat());
               play (p, b, midi, rng);
           }, .seconds = 8.0, .playing = true });
    add ({ .name = "all effects, every type", .setup = allFx, .each = [] (auto& p, int b, auto& midi, auto& rng)
           {
               if (b % 40 == 0) for (auto [id, n] : { std::pair { "rvt", 3 }, { "cho", 5 }, { "drt", 3 }, { "phSt", 3 }, { "dmd", 3 } }) set (p, id, (float) (b / 40 % n));
               play (p, b, midi, rng);
           }, .seconds = 4.0, .playing = true });
    add ({ .name = "arpeggiator on / off / latch", .each = [] (auto& p, int b, auto& midi, auto& rng)
           {
               if (b % 60 == 0) { set (p, "arpOn", b / 60 % 3 != 2 ? 1.0f : 0.0f); set (p, "arpLatch", (float) (b / 60 % 2)); set (p, "arpOct", 2); set (p, "arpMode", (float) (b / 60 % 6)); }
               play (p, b, midi, rng);
           }, .seconds = 6.0, .playing = true });
    add ({ .name = "128 keys held, mono", .setup = [] (auto& p) { set (p, "vm", 2); }, .each = [] (auto&, int b, auto& midi, auto&)
           {
               for (int k = 0; k < 128; ++k)
                   midi.addEvent (b % 4 < 3 ? Midi::noteOn (1, k, (juce::uint8) 100) : Midi::noteOff (1, k), k);
           } });
    add ({ .name = "CC 120 / 121 / 123, panic", .each = [] (auto& p, int b, auto& midi, auto& rng)
           {
               play (p, b, midi, rng);
               if (b % 20 == 15) midi.addEvent (Midi::controllerEvent (1, b / 20 % 3 == 0 ? 120 : b / 20 % 3 == 1 ? 121 : 123, 0), 40);
               if (b % 90 == 120) p.panicWanted = true;
           } });
    add ({ .name = "DAW bypass on / off", .setup = allFx, .bypass = true });
    add ({ .name = "host stops processing (reset)", .setup = allFx, .each = [] (auto& p, int b, auto& midi, auto& rng)
           {
               if (b % 40 == 0) { set (p, "arpOn", (float) (b / 40 % 2)); p.reset(); }
               play (p, b, midi, rng);
           } });
    add ({ .name = "editor open", .editor = true });
    add ({ .name = "keys played on the screen", .onMessageThread = [] (auto& p, int round)
           {
               if (round % 2 == 0) p.keyboardState.noteOn (1, 40 + round / 2 % 40, 0.8f);
               else                p.keyboardState.noteOff (1, 40 + round / 2 % 40, 0.0f);
           }, .editor = true });
    add ({ .name = "voices loaded while playing", .onMessageThread = [] (auto& p, int round)
           {
               p.setCurrentProgram (1 + round % (p.getNumPrograms() - 1));
               p.setTuning (430.0f + (float) (round % 20));
           }, .seconds = 6.0 });
    add ({ .name = "program chosen from the audio thread", .inAudio = [] (auto& p, int b) { if (b % 40 == 20) p.setCurrentProgram (1 + b / 40); } });
    add ({ .name = "SysEx", .each = [] (auto& p, int b, auto& midi, auto& rng)
           {
               static const juce::uint8 data[24] { 0x43 };
               if (b % 10 == 0) midi.addEvent (Midi::createSysExMessage (data, (int) sizeof data), 0);
               play (p, b, midi, rng);
           } });

    bool ok = true;
    for (const auto& c : cases)
        ok &= run (c);

    // 同梱の音色を全部
    const int programs = std::make_unique<DF8Processor>()->getNumPrograms();
    int bad = 0;
    for (int i = 1; i < programs; ++i)
    {
        const auto p = std::make_unique<DF8Processor>();
        p->setCurrentProgram (i);
        p->prepareToPlay (48000.0, 256);
        AllocationWatch::Record record;
        juce::AudioBuffer<float> buffer (2, 256);
        juce::Random rng (i);
        for (int b = 0; b < 100; ++b)
        {
            juce::MidiBuffer midi;
            play (*p, b, midi, rng);
            const AllocationWatch::Scope watch (record);
            p->processBlock (buffer, midi);
        }
        if (record.allocations + record.frees > 0)
        {
            ++bad;
            std::cout << "      " << p->getProgramName (i) << "\n";
            for (const auto& line : AllocationWatch::describe (record))
                std::cout << "      " << line << "\n";
        }
    }
    const bool voices = bad == 0 && programs > 1;
    std::cout << (voices ? "OK  " : "NG  ") << "factory voices: " << programs - 1 << " played, " << bad << " with allocations\n";
    return ok && voices;
}
}

int main (int argc, char** argv)
{
    std::cout << std::unitbuf;
    juce::ScopedJuceInitialiser_GUI juceInit;
    Lang::set (Lang::Id::en, false);
    FactoryVoices::autoInstallEnabled() = false;  // 画面を作っても本物の Voices に書き出さない
    const auto work = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                               : juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("DF8RealtimeTest");
    work.deleteRecursively();
    work.createDirectory();
    VoiceFile::folderOverride() = work.getChildFile ("Voices");
    AppSettings::fileOverride() = work.getChildFile ("settings.json");
    VoiceFile::folderOverride().createDirectory();

    if (! AllocationWatch::install())
    {
        std::cout << "NG  could not watch memory allocation\n";
        return 1;
    }
    if (! watchWorks())
        return 1;
    bool ok = sameSound();
    ok &= deferredProgram();
    ok &= allocationTest();
    std::cout << "\n" << (ok ? "All passed" : "FAILED") << "\n";
    return ok ? 0 : 1;
}
