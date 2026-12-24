// The OS running on the whole machine.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

#include "check.h"
#include "k2_firmware.h"

namespace {

// The program list on the page: the name shown next to a program number, or "".
std::string listedName(const k2::Machine& m, int number) {
    for (int row = 1; row < 7; ++row) {
        const std::string l = m.lcd.line(row);
        if (std::atoi(l.substr(20, 4).c_str()) != number) continue;
        const std::string name = l.substr(24);
        return name.substr(0, name.find_last_not_of(' ') + 1);
    }
    return "";
}

// OS v1.0C has its own 199 programs in the engine ROM at $C608C. They come after the setup ROM's in the OS's table
// (ROM $3F250), and programs with the same number replace them.
bool inFactoryBank(k2::Machine& m, const std::string& text) {
    if (text.empty()) return false;
    std::string rom;
    for (uint32_t a = 0x1C608C; a < 0x200000; ++a) rom += char(m.read8(a));
    return rom.find(text) != std::string::npos;
}

// The selected program is on the fourth line of the page.
int selected(const k2::Machine& m) { return std::atoi(m.lcd.line(3).substr(20, 4).c_str()); }

}  // namespace

TEST(fw_blank_ram_shows_hard_reset) {
    auto m = firmwareMachine();
    if (!m) return;
    m->run(10'000 * kMs);
    CHECK(shows(*m, "HARD RESET") && shows(*m, "CANCEL") && shows(*m, "DIAGNOSTICS"));
}

TEST(fw_boots_to_program_page) {
    auto m = firmwareMachine();
    if (!m) return;
    CHECK(hardReset(*m));
    std::printf("%s", m->screen().c_str());
    for (int n = 1; n <= 4; ++n) CHECK(inFactoryBank(*m, listedName(*m, n)));  // factory programs 1 to 4
}

TEST(fw_two_boots_identical) {
    auto a = firmwareMachine(), b = firmwareMachine();
    if (!a) return;
    CHECK(hardReset(*a) && hardReset(*b));
    CHECK_EQ(a->clocks(), b->clocks());
    CHECK(a->ram() == b->ram());
    CHECK(a->screen() == b->screen());
}

TEST(fw_second_power_on) {
    auto m = firmwareMachine();
    if (!m) return;
    CHECK(m->setRam(savedRam()));
    m->powerOn();
    for (int i = 0; i < 100 && !shows(*m, "ProgramMode"); ++i) {
        CHECK(!shows(*m, "HARD RESET"));
        m->run(100 * kMs);
    }
    CHECK(shows(*m, "ProgramMode"));
}

TEST(fw_early_button) {
    auto m = firmwareMachine();
    if (!m) return;
    m->run(100 * kMs);
    press(*m, Button::Plus);  // harmless in the menu; ENTER here would start the reset by itself
    m->run(3000 * kMs);
    CHECK(shows(*m, "HARD RESET"));
    press(*m, Button::Enter);
    CHECK(toProgramPage(*m));
}

TEST(fw_plus_changes_program) {
    auto m = running();
    if (!m) return;
    CHECK_EQ(selected(*m), 1);
    press(*m, Button::Plus);
    CHECK_EQ(selected(*m), 2);
    CHECK(inFactoryBank(*m, listedName(*m, 2)));
    press(*m, Button::Minus);
    CHECK_EQ(selected(*m), 1);
}

TEST(fw_wheel_changes_program) {
    auto m = running();
    if (!m) return;
    const std::string before = m->screen();
    m->scanner.wheel(1);
    m->run(300 * kMs);
    CHECK_EQ(selected(*m), 2);
    m->scanner.wheel(-1);
    m->run(300 * kMs);
    CHECK(m->screen() == before);
}

TEST(fw_edit_and_exit) {
    auto m = running();
    if (!m) return;
    const std::string before = m->screen();
    press(*m, Button::Edit);
    m->run(300 * kMs);
    CHECK(shows(*m, "EditProg:ALG"));
    press(*m, Button::Exit);
    m->run(300 * kMs);
    CHECK(m->screen() == before);
}

TEST(fw_mode_buttons) {
    auto m = running();
    if (!m) return;
    const struct { Button b; const char* title; } modes[] = {
        {Button::Setup, "SetupMode"}, {Button::QuickAccess, "QuickAccessMode"}, {Button::Master, "MasterMode"},
        {Button::Midi, "MIDIMode"}, {Button::Disk, "DiskMode"}, {Button::Song, "SongMode"},
        {Button::Effects, "EffectsMode"}, {Button::Program, "ProgramMode"}};
    for (const auto& x : modes) {
        press(*m, x.b);
        m->run(300 * kMs);
        CHECK(shows(*m, x.title));
    }
}

TEST(fw_button_pairs) {  // manual 3-5
    auto m = running();
    if (!m) return;
    const auto pair = [&](Button b) { press(*m, Button(k2::pairCode(b))); };
    CHECK_EQ(k2::pairCode(Button::Enter), -1);
    CHECK_EQ(k2::pairCode(Button::Up), k2::pairCode(Button::Down));
    pair(Button::Plus);
    CHECK_EQ(selected(*m), 100);
    pair(Button::Soft3);
    CHECK(shows(*m, "Select what to display"));
    press(*m, Button::Exit);
    for (int i = 0; i < 4; ++i) press(*m, Button::ChanUp);
    for (int i = 0; i < 2; ++i) press(*m, Button::Soft2);  // Octav+
    CHECK(shows(*m, "Channel:5") && shows(*m, "Xpose:24ST"));
    pair(Button::Soft1);
    CHECK(shows(*m, "Xpose:0ST"));
    pair(Button::Soft6);
    CHECK(shows(*m, "Channel:1"));
}

TEST(fw_wheels_reach_midi_out) {
    using k2::Control;
    auto m = running();
    if (!m) return;
    uint8_t b;
    while (m->midiOut(b)) {}
    using Bytes = std::vector<uint8_t>;
    const struct { Control c; int value; Bytes sent; } cases[] = {
        {Control::PitchWheel, 16383, {0xE0, 0x7F, 0x7F}}, {Control::PitchWheel, 8192, {0xE0, 0x00, 0x40}},
        {Control::ModWheel, 85, {0xB0, 1, 85}},           {Control::DataSlider, 100, {0xB0, 6, 100}},
        {Control::Pressure, 80, {0xD0, 62}},  // through the OS's pressure map
        {Control::ControlPedal, 33, {0xB0, 4, 33}},
        {Control::FootSwitch1, 127, {0xB0, 64, 127}},     {Control::FootSwitch2, 127, {0xB0, 66, 127}},
        {Control::FootSwitch1, 0, {0xB0, 64, 0}},         {Control::FootSwitch2, 0, {0xB0, 66, 0}}};
    uint8_t status = 0;
    for (const auto& c : cases) {
        m->scanner.control(c.c, c.value);
        m->run(200 * kMs);
        Bytes sent;
        while (m->midiOut(b)) {
            if (b & 0x80) status = b;
            else if (sent.empty()) sent.push_back(status);
            if (b < 0x80) sent.push_back(b);
        }
        CHECK(sent == c.sent);
    }
}

TEST(fw_leds_follow_mode) {
    auto m = running();
    if (!m) return;
    CHECK_EQ(m->scanner.leds(), 1);
    press(*m, Button::Setup);
    m->run(300 * kMs);
    CHECK_EQ(m->scanner.leds(), 2);
}

TEST(fw387_reaches_program_page) {
    std::vector<uint8_t> ram[2];
    for (auto& r : ram) {
        auto m = firmwareMachine("3.87C");
        if (!m) return;
        CHECK(hardReset(*m));
        CHECK(m->clocks() < 75'000 * kMs);
        CHECK(m->lcd.line(3).find("  1 3rd World Order") != std::string::npos);
        r = m->ram();
    }
    CHECK(ram[0] == ram[1]);
}

TEST(fw387_options) {
    auto m = running("3.87C");
    if (!m) return;
    press(*m, Button::Master);
    m->run(300 * kMs);
    CHECK(shows(*m, "Samples:65536K") && shows(*m, "Memory:761K"));
}

TEST(fw387_warm_start) {
    auto m = firmwareMachine("3.87C");
    if (!m) return;
    CHECK(m->setRam(savedRam387()));
    m->powerOn();
    m->run(4000 * kMs);
    CHECK(m->lcd.line(3).find("  1 3rd World Order") != std::string::npos);
    const uint8_t note[] = {0x90, 60, 100};
    CHECK(m->midi(note, 3));
    double peak = 0, out[480][8];
    for (int i = 0; i < 100; ++i) {
        m->render(out, 480);
        for (const auto& f : out) peak = std::max({peak, std::fabs(f[0]), std::fabs(f[1])});
    }
    CHECK(peak > .05 && peak < 2);
}
