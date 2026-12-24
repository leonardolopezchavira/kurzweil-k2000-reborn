// The plugin without a window. Settings and memory files go to a folder of their own, never to the user's.
#include <atomic>
#include <functional>
#include <thread>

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

int main(int argc, char** argv) {
    std::setbuf(stdout, nullptr);  // a crash keeps what was printed
    const juce::ScopedJuceInitialiser_GUI gui;  // the VST3 host needs the message manager
    return ens_test::run(argc, argv);
}
