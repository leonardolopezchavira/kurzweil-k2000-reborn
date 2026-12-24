// The plugin without a window. Settings and memory files go to a folder of their own, never to the user's.
#include <atomic>
#include <functional>
#include <thread>
#ifdef _WIN32
#include <share.h>
#endif

#include "Panel.h"
#include "Processor.h"
#include "check.h"
#include "k2_firmware.h"

namespace {

// A fresh settings folder, thrown away at the end. ready: with the ROM folder chosen and factory memory made.
struct Folder {
    explicit Folder(bool ready = true)
        : dir(juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("k2_app_tests_" + juce::Uuid().toString())) {
        dir.createDirectory();
#ifdef _WIN32
        _putenv_s("K2_SETTINGS_DIR", dir.getFullPathName().toRawUTF8());
#else
        setenv("K2_SETTINGS_DIR", dir.getFullPathName().toRawUTF8(), 1);
#endif
        if (!ready) return;
        dir.getChildFile("settings.xml").replaceWithText("<PROPERTIES><VALUE name=\"romFolder\" val=\"" + juce::File(K2_ROM_DIR).getFullPathName() + "\"/></PROPERTIES>");
        dir.getChildFile("factory-1.0C.nv").replaceWithData(savedRam().data(), savedRam().size());
    }
    ~Folder() { dir.deleteRecursively(); }
    juce::File dir;
};

bool noRoms() {
    if (!savedRam().empty()) return false;
    std::puts("  skip: no ROMs");
    return true;
}

using Event = std::pair<int, juce::MidiMessage>;  // block, message

// Plays blocks; returns every sample of every channel, one after the other.
std::vector<float> play(juce::AudioProcessor& p, int blocks, const std::vector<Event>& events = {}, int size = 480) {
    juce::AudioBuffer<float> audio(p.getTotalNumOutputChannels(), size);
    juce::MidiBuffer midi;
    std::vector<float> all;
    for (int b = 0; b < blocks; ++b) {
        if (b % 10 == 9) juce::Thread::sleep(1);  // a real callback leaves gaps too
        midi.clear();
        for (const auto& e : events)
            if (e.first == b) midi.addEvent(e.second, 0);
        const juce::ScopedLock lock(p.getCallbackLock());
        p.processBlock(audio, midi);
        for (int c = 0; c < audio.getNumChannels(); ++c) all.insert(all.end(), audio.getReadPointer(c), audio.getReadPointer(c) + size);
    }
    return all;
}

float loudest(const std::vector<float>& v) {
    float most = 0;
    for (float x : v) most = std::max(most, std::abs(x));
    return most;
}

std::string screen(K2Processor& p) {
    std::string s;
    p.withEngine([&](k2::app::Engine& e) { s = e.machine().screen(); });
    return s;
}
std::string chosen(K2Processor& p) { return screen(p).substr(3 * 41 + 20, 20); }  // the program's line on the page

bool started(K2Processor& p) { return p.withEngine([](k2::app::Engine&) {}); }

juce::MidiMessage note(bool on, int key = 60) { return on ? juce::MidiMessage::noteOn(1, key, juce::uint8(100)) : juce::MidiMessage::noteOff(1, key); }

juce::MemoryBlock stateOf(juce::AudioProcessor& p) {
    juce::MemoryBlock b;
    p.getStateInformation(b);
    return b;
}
juce::String memoryIn(const juce::MemoryBlock& state) {
    const auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), int(state.getSize()));
    const auto* m = xml ? xml->getChildByName("MEMORY") : nullptr;
    return m ? m->getStringAttribute("os") + ":" + m->getAllSubText() : juce::String();
}
juce::MemoryBlock withMemory(const juce::MemoryBlock& state, const std::function<void(juce::XmlElement&)>& change) {
    auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), int(state.getSize()));
    change(*xml->getChildByName("MEMORY"));
    juce::MemoryBlock b;
    juce::AudioProcessor::copyXmlToBinary(*xml, b);
    return b;
}
void load(juce::AudioProcessor& p, const juce::MemoryBlock& state) { p.setStateInformation(state.getData(), int(state.getSize())); }

void set(K2Processor& p, const char* id, float v) { p.params().getParameter(id)->setValueNotifyingHost(v); }
float get(K2Processor& p, const char* id) { return p.params().getParameter(id)->getValue(); }

bool waitUntil(const std::function<bool()>& done, int ms) {
    for (const auto end = juce::Time::getMillisecondCounter() + juce::uint32(ms); juce::Time::getMillisecondCounter() < end;) {
        if (done()) return true;
        juce::Thread::sleep(20);
    }
    return done();
}

}  // namespace

TEST(app_parameters) {
    Folder f(false);
    K2Processor p(false);
    juce::StringArray ids;
    for (auto* x : p.getParameters()) ids.add(dynamic_cast<juce::AudioProcessorParameterWithID*>(x)->paramID);
    CHECK(ids.joinIntoString(" ") == "volume pitchWheel modWheel dataSlider pressure controlPedal footSwitch1 footSwitch2");
    CHECK(get(p, "volume") == 1 && get(p, "pitchWheel") == .5f);
    for (int i = 2; i < 8; ++i) CHECK(p.getParameters()[i]->getValue() == 0);
}

TEST(app_buses) {
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    CHECK_EQ(p.getBusCount(false), 5);
    CHECK_EQ(p.getTotalNumOutputChannels(), 2);
    auto layout = p.getBusesLayout();
    layout.outputBuses.set(1, juce::AudioChannelSet::stereo());
    layout.outputBuses.set(3, juce::AudioChannelSet::stereo());
    CHECK(p.setBusesLayout(layout));
    CHECK_EQ(p.getTotalNumOutputChannels(), 6);
    p.prepareToPlay(48000, 480);
    set(p, "volume", .5f);
    play(p, 1);
    const auto all = play(p, 50, {{0, note(true)}});
    double wrong = 0, c = 0, a = 0;
    for (size_t b = 1; b < 50; ++b)
        for (size_t i = 0; i < 480; ++i) {
            const float* x = &all[b * 6 * 480 + i];
            wrong = std::max(wrong, std::abs(double(x[0]) - (x[2 * 480] + x[4 * 480]) / 16.));  // Mix is all pairs; this program is on A
            a = std::max(a, std::abs(double(x[2 * 480])));
            c = std::max(c, std::abs(double(x[4 * 480])));
        }
    CHECK(a > .01 && c == 0 && wrong < 1e-6);
    layout.outputBuses.set(0, juce::AudioChannelSet::mono());
    CHECK(!p.checkBusesLayoutSupported(layout));
}

TEST(app_first_start) {
    if (noRoms()) return;
    Folder f(false);
    K2Processor p(false);
    auto t = juce::Time::getMillisecondCounter();
    p.prepareToPlay(44100, 512);
    CHECK(!started(p) && p.message().contains("ROM"));
    CHECK(loudest(play(p, 5, {{0, note(true)}})) == 0);
    juce::String err;
    CHECK(!p.setRomFolder(f.dir, err) && err.contains("eng_hi") && err.contains("fx"));
    CHECK(p.setRomFolder(juce::File(K2_ROM_DIR), err));
    CHECK(juce::Time::getMillisecondCounter() - t < 1000);
    CHECK(p.message().contains("First start"));
    CHECK(waitUntil([&] { return started(p); }, 30000));
    CHECK(p.message().isEmpty() && f.dir.getChildFile("factory-1.0C.nv").getSize() == 0x42000);
    CHECK(loudest(play(p, 50, {{0, note(true)}})) > .003f);
    t = juce::Time::getMillisecondCounter();
    K2Processor again(false);
    again.prepareToPlay(44100, 512);
    CHECK(started(again) && juce::Time::getMillisecondCounter() - t < 2000);
}

TEST(app_rom_names_dont_matter) {
    if (noRoms()) return;
    Folder f(false);
    const auto roms = f.dir.getChildFile("some/where");
    roms.createDirectory();
    int n = 0;
    for (const auto& r : juce::File(K2_ROM_DIR).findChildFiles(juce::File::findFiles, false)) r.copyFileTo(roms.getChildFile("x" + juce::String(++n)));
    K2Processor p(false);
    juce::String err;
    CHECK(p.setRomFolder(roms.getParentDirectory(), err));
}

TEST(app_state_round_trip) {
    if (noRoms()) return;
    Folder f;
    K2Processor a(false), b(false);
    a.prepareToPlay(48000, 480);
    set(a, "modWheel", .5f);
    play(a, 150, {{0, juce::MidiMessage::programChange(1, 84)}, {0, juce::MidiMessage::programChange(10, 24)}});
    CHECK_EQ(std::atoi(chosen(a).c_str()), 84);
    const auto state = stateOf(a);
    std::printf("  %d bytes\n", int(state.getSize()));
    b.prepareToPlay(48000, 480);
    CHECK_EQ(std::atoi(chosen(b).c_str()), 1);
    load(b, state);
    play(b, 50);
    CHECK(chosen(b) == chosen(a));
    CHECK(std::abs(get(b, "modWheel") - .5f) < 1e-6);
    for (int i = 0; i < 9; ++i) {
        for (int down : {1, 0}) b.withEngine([&](k2::app::Engine& e) { e.post({k2::app::PanelEvent::Button, uint8_t(Button::ChanUp), int16_t(down)}); });
        play(b, 30);
    }
    CHECK(screen(b).find("Channel:10") != std::string::npos && std::atoi(chosen(b).c_str()) == 24);
}

TEST(app_state_that_cannot_be_used) {  // saved again, the memory is the same, letter for letter
    if (noRoms()) return;
    Folder f;
    K2Processor a(false);
    a.prepareToPlay(48000, 480);
    play(a, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
    const auto good = stateOf(a);
    CHECK(memoryIn(good).startsWith("1.0C:") && memoryIn(good).length() > 1000);
    {
        Folder empty(false);
        K2Processor b(false);
        load(b, good);
        CHECK(!started(b) && b.message().contains("ROM"));
        CHECK(memoryIn(stateOf(b)) == memoryIn(good));
        b.prepareToPlay(48000, 480);
        CHECK(memoryIn(stateOf(b)) == memoryIn(good));
        juce::String err;
        CHECK(b.setRomFolder(juce::File(K2_ROM_DIR), err));  // now the project's memory is used, not the factory's
        CHECK(waitUntil([&] { return started(b); }, 30000));
        play(b, 10);
        CHECK(b.message().isEmpty() && std::atoi(chosen(b).c_str()) == 84);
    }
    const Folder again;
    const auto other = withMemory(good, [](juce::XmlElement& m) { m.setAttribute("os", "9.99"); });
    const auto cut = withMemory(good, [](juce::XmlElement& m) {
        const auto text = m.getAllSubText();
        m.deleteAllTextElements();
        m.addTextElement(text.substring(0, text.length() / 2));
    });
    const auto junk = withMemory(good, [](juce::XmlElement& m) {
        m.deleteAllTextElements();
        m.addTextElement("not base64 at all!");
    });
    for (const auto& state : {other, cut, junk}) {
        K2Processor b(false);
        load(b, state);
        b.prepareToPlay(48000, 480);
        CHECK(started(b) && b.message().contains("stays in the project"));
        play(b, 50, {{0, juce::MidiMessage::programChange(1, 3)}});
        CHECK(memoryIn(stateOf(b)) == memoryIn(state));
        b.restartMachine();
        CHECK(memoryIn(stateOf(b)) == memoryIn(state));
        b.eraseMemory();
        CHECK(started(b) && b.message().isEmpty() && memoryIn(stateOf(b)) != memoryIn(state));
        load(b, good);
        CHECK(b.message().isEmpty() && std::atoi(chosen(b).c_str()) == 84);
        load(b, juce::MemoryBlock("rubbish", 7));
        load(b, {});
        CHECK(std::atoi(chosen(b).c_str()) == 84);
    }
}

TEST(app_state_while_playing) {
    if (noRoms()) return;
    Folder f;
    std::vector<Event> events;
    for (int i = 0; i < 60; ++i) events.push_back({i * 16, note(i % 3 != 2, 48 + i / 3)});
    events.push_back({500, juce::MidiMessage::programChange(1, 9)});
    std::vector<float> audio[2];
    for (bool saving : {false, true}) {
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        std::atomic<bool> stop{false};
        int saves = 0;
        std::thread saver([&] {
            for (; saving && !stop; ++saves) stateOf(p), juce::Thread::sleep(20);
        });
        audio[saving] = play(p, 1000, events);
        stop = true;
        saver.join();
        if (saving) std::printf("  %d saves\n", saves);
        CHECK(!saving || saves > 10);
    }
    CHECK(audio[0] == audio[1]);
}

TEST(app_state_order) {
    if (noRoms()) return;
    Folder f;
    K2Processor a(false);
    a.prepareToPlay(48000, 480);
    play(a, 150, {{0, juce::MidiMessage::programChange(1, 5)}});
    const auto state = stateOf(a);
    K2Processor b(false);
    load(b, state);  // before prepareToPlay, and twice
    load(b, state);
    b.prepareToPlay(44100, 512);
    CHECK(chosen(b) == chosen(a) && loudest(play(b, 50, {{0, note(true)}})) > .003f);
    b.prepareToPlay(96000, 512);  // the note goes on, and stops on its key-up
    CHECK(loudest(play(b, 50)) > .003f);
    play(b, 1000, {{0, note(false)}});
    CHECK(loudest(play(b, 100)) < 1e-4f);
    play(b, 20, {{0, note(true)}});
    load(b, state);  // a held note is gone with the old machine
    CHECK(loudest(play(b, 300)) < 1e-4f);
}

TEST(app_odd_blocks) {
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(44100, 512);
    CHECK_EQ(p.getLatencySamples(), k2::app::Engine::latency(44100));
    for (int size : {1, 4096, 1024, 0, 513}) play(p, 5, {{0, note(true)}, {2, note(false)}}, size);
    CHECK(loudest(play(p, 20, {{0, note(true)}}, 1024)) > .003f);
    juce::AudioBuffer<float> audio(2, 512);
    juce::MidiBuffer midi;
    midi.addEvent(note(false), 5000);  // behind the block's end
    audio.setSample(0, 0, 1.f);
    p.processBlockBypassed(audio, midi);
    CHECK(audio.getMagnitude(0, 512) == 0);
    play(p, 600);
    CHECK(loudest(play(p, 20)) < 1e-4f);
}

TEST(app_midi_out) {
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    set(p, "modWheel", 1);
    std::vector<juce::MidiMessage> out;
    juce::AudioBuffer<float> audio(2, 480);
    for (int i = 0; i < 20; ++i) {
        juce::MidiBuffer midi;
        midi.addEvent(note(true), 0);  // the DAW's own notes don't come back
        p.processBlock(audio, midi);
        for (const auto m : midi) out.push_back(m.getMessage());
    }
    CHECK(out.size() == 1 && out[0].isControllerOfType(1) && out[0].getControllerValue() == 127);
}

TEST(app_daw_clock) {
    if (noRoms()) return;
    struct Head : juce::AudioPlayHead {
        double at = 0;
        juce::Optional<PositionInfo> getPosition() const override {
            PositionInfo i;
            i.setIsPlaying(true);
            i.setPpqPosition(at);
            i.setBpm(120);
            return i;
        }
    } head;
    Folder f;
    std::string page[2];
    for (bool playing : {false, true}) {  // the K2000's sequencer, set to external clock, follows it: here only that it is sent and harmless
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        if (playing) p.setPlayHead(&head);
        juce::AudioBuffer<float> audio(2, 480);
        juce::MidiBuffer midi;
        for (int i = 0; i < 200; ++i, head.at += .02) p.processBlock(audio, midi);
        page[playing] = screen(p);
        p.setPlayHead(nullptr);
    }
    CHECK(page[0] == page[1] && !page[0].empty());
}

TEST(app_memory_file) {
    if (noRoms()) return;
    Folder f;
    const auto file = f.dir.getChildFile("memory-1.0C.nv");
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
        CHECK(memoryIn(stateOf(p)).isEmpty());  // the file is its place
        CHECK(!file.exists());
    }
    CHECK_EQ(file.getSize(), 0x42000);
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK_EQ(std::atoi(chosen(p).c_str()), 84);
        p.eraseMemory();
        CHECK_EQ(std::atoi(chosen(p).c_str()), 1);
    }
    file.replaceWithText("short");
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK(started(p) && p.message().contains(".old"));
    }
    CHECK(f.dir.getChildFile("memory-1.0C.nv.old").loadFileAsString() == "short" && file.getSize() == 0x42000);
}

TEST(app_folder_chosen_in_another_instance) {
    if (noRoms()) return;
    Folder f(false);
    f.dir.getChildFile("factory-1.0C.nv").replaceWithData(savedRam().data(), savedRam().size());
    K2Processor a(false), b(false);
    for (auto* p : {&a, &b}) p->prepareToPlay(48000, 480);
    b.timerCallback();
    CHECK(!started(a) && !started(b));
    juce::String err;
    CHECK(a.setRomFolder(juce::File(K2_ROM_DIR), err));
    b.timerCallback();
    CHECK(started(b) && b.message().isEmpty());
}

TEST(app_never_goes_to_sleep) {  // the machine runs, and its panel works, without notes too
    Folder f(false);
    CHECK(std::isinf(K2Processor(false).getTailLengthSeconds()));
}

TEST(app_second_window) {
    if (noRoms()) return;
    Folder f;
    const auto file = f.dir.getChildFile("memory-1.0C.nv");
    std::string first, second;
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
        for (int i = 0; i < 30; ++i) p.timerCallback();  // a minute
        CHECK(file.exists());
        std::thread([&] {  // the lock belongs to a thread, so another one stands in for the other program
            {
                K2Processor q(true);
                q.prepareToPlay(48000, 480);
                CHECK(started(q) && q.message().contains("already open"));
                q.eraseMemory();
                play(q, 150, {{0, juce::MidiMessage::programChange(1, 5)}});
                CHECK_EQ(std::atoi(chosen(q).c_str()), 5);
                CHECK(file.exists());
            }
        }).join();
        CHECK(p.message().isEmpty());
    }
    K2Processor p(true);
    p.prepareToPlay(48000, 480);
    CHECK_EQ(std::atoi(chosen(p).c_str()), 84);
}

#ifdef _WIN32
TEST(app_memory_file_in_use) {  // by a backup program, say: it is not touched
    if (noRoms()) return;
    Folder f;
    const auto file = f.dir.getChildFile("memory-1.0C.nv");
    auto mine = savedRam();
    mine[100] ^= 0xFF;
    file.replaceWithData(mine.data(), mine.size());
    {
        std::FILE* held = _fsopen(file.getFullPathName().toRawUTF8(), "rb", _SH_DENYRW);
        CHECK(held);
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK(started(p) && p.message().contains("could not be read"));
        if (held) std::fclose(held);
        for (int i = 0; i < 30; ++i) p.timerCallback();  // a minute
    }
    juce::MemoryBlock now;
    file.loadFileAsData(now);
    CHECK(now == juce::MemoryBlock(mine.data(), mine.size()));
}
#endif

TEST(app_first_start_everything_wrong) {  // unreadable project memory arrives while the factory's is made, and that can't be saved
    if (noRoms()) return;
    Folder f;
    const auto factory = f.dir.getChildFile("factory-1.0C.nv");
    factory.deleteFile();
    factory.getChildFile("in the way").create();
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    CHECK(p.message().contains("First start"));
    juce::XmlElement xml("K2000Reborn");
    auto* m = xml.createNewChildElement("MEMORY");
    m->setAttribute("os", "1.0C");
    m->addTextElement("nonsense");
    juce::MemoryBlock state;
    juce::AudioProcessor::copyXmlToBinary(xml, state);
    load(p, state);
    CHECK(waitUntil([&] { return started(p); }, 30000));
    CHECK(p.message().contains("damaged") && memoryIn(stateOf(p)) == "1.0C:nonsense");
}

TEST(app_vst3_loads) {
    if (noRoms()) return;
    Folder f;
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile(types, K2_VST3_PATH);
    CHECK_EQ(types.size(), 1);
    if (types.isEmpty()) return;
    CHECK(types[0]->name == "K2000 Reborn" && types[0]->manufacturerName == "Anthony C. Bartman" && types[0]->isInstrument);
    juce::String err;
    auto a = format.createInstanceFromDescription(*types[0], 44100, 480, err);
    auto b = format.createInstanceFromDescription(*types[0], 44100, 480, err);
    CHECK(a && b);
    if (!a || !b) return std::printf("  %s\n", err.toRawUTF8()), void();
    for (auto* p : {a.get(), b.get()}) {
        p->disableNonMainBuses();
        p->prepareToPlay(44100, 480);
    }
    const auto first = play(*a, 60, {{0, juce::MidiMessage::programChange(1, 5)}, {40, note(true)}});
    CHECK(loudest(first) > .003f && a->getLatencySamples() == k2::app::Engine::latency(44100));
    play(*a, 100, {{0, note(false)}});
    load(*b, stateOf(*a));
    play(*b, 100);
    const auto x = play(*b, 40, {{0, note(true)}});
    CHECK(loudest(x) > .003f);
}

TEST(app_together) {  // four instances for a minute, with saves and restarts, sound as each does alone
    if (noRoms()) return;
    Folder f;
    const auto run = [](int which, bool save) {
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        std::atomic<bool> done{false};
        std::thread saver([&] { while (save && !done) stateOf(p), juce::Thread::sleep(37); });
        std::vector<float> all;
        for (int part = 0; part < 6; ++part) {
            const auto more = play(p, 1000, {{0, juce::MidiMessage::programChange(1, 10 * which + part + 1)}, {30, note(true)}, {31, note(true, 64)}, {400, note(false)}, {500, note(true, 48)}});
            CHECK(loudest(more) > .001f);
            all.insert(all.end(), more.begin(), more.end());
            if (part % 2) p.restartMachine();  // with a key down
        }
        done = true;
        saver.join();
        return all;
    };
    std::vector<float> alone[4], together[4];
    std::vector<std::thread> threads;
    for (int i = 0; i < 4; ++i) threads.emplace_back([&, i] { together[i] = run(i, true); });
    for (auto& t : threads) t.join();
    for (int i = 0; i < 4; ++i) {
        alone[i] = run(i, false);
        CHECK(alone[i] == together[i]);
    }
}

TEST(speed) {  // by hand, on a quiet computer: k2_app_tests speed
    if (noRoms()) return;
    Folder f;
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile(types, K2_VST3_PATH);
    if (types.isEmpty()) return;
    for (int rate : {44100, 48000})
        for (int program : {2, 98, 24, 99}) {
            juce::String err;
            auto p = format.createInstanceFromDescription(*types[0], rate, 128, err);
            p->disableNonMainBuses();
            p->prepareToPlay(rate, 128);
            play(*p, 200, {{0, juce::MidiMessage::programChange(1, program)}}, 128);
            juce::AudioBuffer<float> audio(p->getTotalNumOutputChannels(), 128);
            const int held = 20 * rate / 128, again = 2 * rate / 128, blocks = held + 10 * rate / 128;
            double sum = 0, after = 0, worst = 0;
            int late = 0;
            for (int b = 0; b < blocks; ++b) {
                juce::MidiBuffer midi;
                for (int k = 0; k < 24; ++k) {  // 24 keys held, struck again every 2 s, when most voices sleep
                    if (b < held && b % again == 0) midi.addEvent(note(true, 40 + 2 * k), k);
                    if (b % again == again - 100) midi.addEvent(note(false, 40 + 2 * k), k);
                }
                const auto start = juce::Time::getHighResolutionTicks();
                p->processBlock(audio, midi);
                const double ms = 1000 * juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - start);
                (b < held ? sum : after) += b < held || b >= held + 5 * rate / 128 ? ms : 0;
                worst = std::max(worst, ms);
                late += ms > 128000. / rate;
            }
            const double percent = sum / 200;
            std::printf("  %d Hz, program %d: %.1f %% of a core, %.1f %% after the notes, longest block %.2f ms, late %d of %d\n", rate, program, percent, after / 50, worst, late, blocks);
            CHECK(percent <= 25 && (after / 50 < 12 || program == 2) && late == 0);  // 2 fades for 10 s
        }
}

namespace {

using k2::app::PanelEvent;

// The panel with a mouse, in the drawing's coordinates, whatever the size.
struct Mouse {
    explicit Mouse(Panel& p) : panel(p) {
        p.post = [this](const PanelEvent& e) { sent.push_back({int(e.kind), int(e.code), int(e.value)}); };
    }
    juce::MouseEvent event(juce::Point<float> p, bool right) {
        const auto now = juce::Time::getCurrentTime();
        return {juce::Desktop::getInstance().getMainMouseSource(), p * (float(panel.getWidth()) / Panel::kWidth),
                right ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, &panel, &panel, now, p, now, 1, false};
    }
    void down(juce::Point<float> p, bool right = false) { panel.mouseDown(event(last = p, right)); }
    void drag(juce::Point<float> p) { panel.mouseDrag(event(last = p, false)); }
    void up() { panel.mouseUp(event(last, false)); }
    std::vector<std::array<int, 3>> take() { return std::exchange(sent, {}); }
    Panel& panel;
    juce::Point<float> last;
    std::vector<std::array<int, 3>> sent;
};
using Sent = std::vector<std::array<int, 3>>;

juce::Point<float> middle(const char* id) {
    for (const auto& i : Panel::items())
        if (std::string(i.id) == id) return i.area().getCentre();
    CHECK(false);
    return {};
}

juce::Image painted(Panel& p) { return p.createComponentSnapshot(p.getLocalBounds(), false, 1); }

float brightness(const juce::Image& image, juce::Rectangle<int> r) {
    double sum = 0;
    for (int y = r.getY(); y < r.getBottom(); ++y)
        for (int x = r.getX(); x < r.getRight(); ++x) sum += double(image.getPixelAt(x, y).getBrightness());
    return float(sum / (r.getWidth() * r.getHeight()));
}

}  // namespace

TEST(app_panel_buttons) {
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    const auto drawing = juce::parseXML(juce::File(K2_DOCS_DIR).getChildFile("2026-12-24-panel.svg"));
    for (float scale : {.6f, 1.f, 1.7f}) {
        panel.setSize(int(1200 * scale), int(560 * scale));
        Mouse m(panel);
        for (const auto& b : k2::kButtons) {
            m.down(middle(b.name));
            CHECK(m.take() == (Sent{{0, int(b.code), 1}}));
            m.up();
            CHECK(m.take() == (Sent{{0, int(b.code), 0}}));
        }
    }
    int found = 0;
    for (const auto* e : drawing->getChildIterator())
        for (const auto& i : Panel::items())
            if (e->getStringAttribute("id") == i.id) {
                ++found;
                CHECK(i.area() == juce::Rectangle<float>(float(e->getDoubleAttribute("x")), float(e->getDoubleAttribute("y")), float(e->getDoubleAttribute("width")), float(e->getDoubleAttribute("height"))));
            }
    CHECK_EQ(found, int(Panel::items().size()));
    for (const auto& a : Panel::items())
        for (const auto& b : Panel::items()) CHECK(&a == &b || !a.area().intersects(b.area()));
}

TEST(app_panel_pairs) {
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    Mouse m(panel);
    const auto look = [&](const char* id) {
        const auto r = juce::Rectangle<int>(8, 8).withCentre(middle(id).toInt()).translated(-12, 0);
        return brightness(painted(panel), r);
    };
    const float rest = look("soft2");
    for (const char* id : {"soft1", "soft2"}) {
        m.down(middle(id), true);
        CHECK(look("soft1") > rest + .1f && look("soft2") > rest + .1f && look("soft3") < rest + .1f);
        m.up();
        CHECK(m.take() == (Sent{{0, 0x28, 1}, {0, 0x28, 0}}));
        CHECK(look("soft1") < rest + .1f);
    }
    m.down(middle("enter"), true);
    m.up();
    CHECK(m.take().empty());
}

TEST(app_panel_controls) {
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    Mouse m(panel);
    struct Gestures : juce::AudioProcessorListener {
        void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
        void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&) override {}
        void audioProcessorParameterChangeGestureBegin(juce::AudioProcessor*, int) override { ++begun; }
        void audioProcessorParameterChangeGestureEnd(juce::AudioProcessor*, int) override { ++ended; }
        int begun = 0, ended = 0;
    } gestures;
    p.addListener(&gestures);
    const struct { const char* id; float by, value; } drags[] = {
        {"volume", 80, .5f}, {"dataSlider", -40, .25f}, {"modWheel", -70, .5f}, {"controlPedal", -500, 1}, {"modWheel", 500, 0}};
    int n = 0;
    for (const auto& d : drags) {
        m.down(middle(d.id));
        m.drag(middle(d.id) + juce::Point<float>(5, d.by));
        CHECK(std::abs(get(p, d.id) - d.value) < .001f);
        CHECK(gestures.begun == ++n && gestures.ended == n - 1);
        m.up();
        CHECK(std::abs(get(p, d.id) - d.value) < .001f && gestures.ended == n);
        set(p, d.id, std::string(d.id) == "volume" ? 1.f : 0.f);
    }
    m.down(middle("pitchWheel"));
    m.drag(middle("pitchWheel") + juce::Point<float>(0, -70));
    CHECK(get(p, "pitchWheel") == 1);
    m.up();
    CHECK(get(p, "pitchWheel") == .5f);
    m.down(middle("footSwitch1"));
    CHECK(get(p, "footSwitch1") == 1);
    m.up();
    CHECK(get(p, "footSwitch1") == 0);
    m.down(middle("footSwitch2"), true);  // held
    m.up();
    CHECK(get(p, "footSwitch2") == 1);
    m.down(middle("footSwitch2"));
    m.up();
    CHECK(get(p, "footSwitch2") == 0 && gestures.begun == gestures.ended && m.take().empty());

    const auto centre = Panel::wheel().getCentre();
    juce::MouseWheelDetails notch{0, .47f, false, false, false};
    panel.mouseWheelMove(m.event(centre, false), notch);
    notch.deltaY = -.47f;
    panel.mouseWheelMove(m.event(Panel::display().getCentre(), false), notch);
    panel.mouseWheelMove(m.event(middle("enter"), false), notch);
    CHECK(m.take() == (Sent{{1, 0, 1}, {1, 0, -1}}));
    int clicks = 0;
    m.down(centre.getPointOnCircumference(30, 3));  // over the point where angles jump
    for (int i = 1; i <= 36; ++i) {
        m.drag(centre.getPointOnCircumference(30, 3 + float(i) * juce::MathConstants<float>::pi / 18));
        for (const auto& s : m.take()) clicks += s[2];
        CHECK(std::abs(clicks - i) <= 1);
    }
    CHECK_EQ(clicks, 36);
    m.drag(centre.getPointOnCircumference(30, 3 - juce::MathConstants<float>::pi / 18));
    CHECK(m.take() == (Sent{{1, 0, -1}}));
    m.up();
    p.removeListener(&gestures);
}

TEST(app_panel_keys) {
    Folder f(false);
    K2Processor p(false);
    const auto keys = Panel::keys();
    Sent end;
    {
        Panel panel(p);
        Mouse m(panel);
        m.down({keys.getX() + 2, keys.getBottom() - 1});
        m.up();
        CHECK(m.take() == (Sent{{2, 36, 127}, {2, 36, 0}}));
        m.down({keys.getRight() - 2, keys.getY() + 1});
        m.up();
        CHECK(m.take() == (Sent{{2, 96, 1}, {2, 96, 0}}));
        m.down({keys.getX() + 23, keys.getY() + 59});  // the first black key
        m.drag({keys.getX() + 35, keys.getY() + 150});
        m.drag({keys.getX() + 36, keys.getY() + 160});
        const auto sent = m.take();
        CHECK(sent.size() == 3 && sent[0][1] == 37 && std::abs(sent[0][2] - 64) < 2 && sent[1] == (std::array<int, 3>{2, 37, 0}) && sent[2][1] == 38);
        panel.post = [&](const PanelEvent& e) { end.push_back({int(e.kind), int(e.code), int(e.value)}); };
    }
    CHECK(end == (Sent{{2, 38, 0}}));  // the panel closed with a key down
}

TEST(app_panel_screen) {
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    Panel panel(p);  // before any sound was asked for
    panel.setSize(2400, 1120);
    auto image = painted(panel);
    const auto paper = juce::Colour(0xffb9cfe8).getBrightness();
    int wrong = 0, lit = 0;
    p.withEngine([&](k2::app::Engine& e) {
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 240; ++x) {
                const auto c = image.getPixelAt(int(2 * (122 + (float(x) + .5f) * 2.25f)), int(2 * (62 + (float(y) + .5f) * 2.25f)));
                const bool dark = c.getBrightness() < paper / 2;
                wrong += dark != e.machine().lcd.pixel(x, y);
                lit += dark;
            }
    });
    CHECK(wrong == 0 && lit > 500);
    const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile("build-app/panels");
    dir.createDirectory();
    for (int percent : {60, 100, 150, 200}) {
        panel.setSize(12 * percent, 28 * percent / 5);
        juce::MemoryOutputStream png;
        juce::PNGImageFormat().writeImageToStream(painted(panel), png);
        dir.getChildFile("panel-" + juce::String(percent) + ".png").replaceWithData(png.getData(), png.getDataSize());
    }
    float level[2];
    for (int i : {0, 1}) {
        p.withEngine([&](k2::app::Engine& e) { for (int b : {0xB1, 0x00, i ? 0x60 : 0x20}) e.machine().scanner.fromOs(uint8_t(b)); });
        play(p, 10);
        panel.timerCallback();
        level[i] = brightness(painted(panel), (Panel::display() * 2).toNearestInt());
    }
    CHECK(level[0] > level[1] + .01f);
    panel.settingsPage().open();
    juce::MemoryOutputStream png;
    juce::PNGImageFormat().writeImageToStream(painted(panel), png);
    dir.getChildFile("settings.png").replaceWithData(png.getData(), png.getDataSize());
}

TEST(app_panel_works_the_machine) {  // through the queue, down to the OS
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    Panel panel(p);
    Mouse events(panel);
    panel.post = [&](const PanelEvent& e) { p.withEngine([&](k2::app::Engine& engine) { CHECK(engine.post(e)); }); };
    events.down(middle("setup"));
    events.up();
    play(p, 40);
    CHECK(screen(p).find("SetupMode") != std::string::npos);
    const auto led = [&](const char* id) { return painted(panel).getPixelAt(int(middle(id).x) + 30, int(middle(id).y)).getRed(); };
    panel.timerCallback();
    CHECK(led("setup") > 200 && led("program") < 100);
}

TEST(app_panel_messages) {
    Folder f(false);
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    Panel panel(p);
    const auto image = painted(panel);
    bool text = false;
    for (int x = 130; x < 650 && !text; ++x) text = image.getPixelAt(x, 134).getBrightness() < .5f;
    CHECK(text && p.message().contains("ROM"));
    Mouse m(panel);
    CHECK(!panel.settingsPage().isVisible());
    m.down(middle("settings"));
    m.up();
    CHECK(panel.settingsPage().isVisible());
}

TEST(app_panel_remembers_its_size) {
    Folder f(false);
    K2Processor p(false);
    { Panel(p).setSize(900, 420); }
    Panel again(p);
    CHECK(again.getWidth() == 900 && again.getHeight() == 420);
}

int main(int argc, char** argv) {
    std::setbuf(stdout, nullptr);  // a crash keeps what was printed
    const juce::ScopedJuceInitialiser_GUI gui;  // the VST3 host needs the message manager
    return ens_test::run(argc, argv);
}
