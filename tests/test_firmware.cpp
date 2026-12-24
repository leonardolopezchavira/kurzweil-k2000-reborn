// OS v1.0C running on the whole machine.
#include <cstdlib>
#include <string>

#include "check.h"
#include "k2/buttons.h"
#include "k2_firmware.h"

namespace {

using k2::Button;

constexpr uint64_t kMs = 16'000;

bool shows(const k2::Machine& m, const char* text) { return m.screen().find(text) != std::string::npos; }

// Runs until the program page has settled, 180 s of machine time at most; false if it never shows.
bool toProgramPage(k2::Machine& m) {
    for (int i = 0; i < 180; ++i) {
        m.run(1000 * kMs);
        if (!shows(m, "ProgramMode")) continue;
        m.run(1000 * kMs);
        return true;
    }
    return false;
}

void press(k2::Machine& m, k2::Button b) {
    const auto code = uint8_t(b);
    m.scanner.button(code, true);
    m.run(100 * kMs);
    m.scanner.button(code, false);
    m.run(200 * kMs);
}

bool hardReset(k2::Machine& m) {
    m.run(3000 * kMs);
    press(m, Button::Enter);
    return toProgramPage(m);
}

// Battery RAM right after a hard reset, made once.
const std::vector<uint8_t>& savedRam() {
    static const std::vector<uint8_t> ram = [] {
        auto m = firmwareMachine();
        return m && hardReset(*m) ? m->ram() : std::vector<uint8_t>{};
    }();
    return ram;
}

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

// A machine on its program page, started from saved battery RAM.
std::unique_ptr<k2::Machine> running() {
    auto m = firmwareMachine();
    if (!m) return m;
    CHECK(m->setRam(savedRam()));
    m->powerOn();
    m->run(4000 * kMs);
    CHECK(shows(*m, "ProgramMode"));
    return m;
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
