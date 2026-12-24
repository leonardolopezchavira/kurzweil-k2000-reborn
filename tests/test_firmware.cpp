// OS v1.0C running on the whole machine.
#include <cstdlib>
#include <string>

#include "check.h"
#include "k2_firmware.h"

namespace {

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

void press(k2::Machine& m, uint8_t code) {
    m.scanner.button(code, true);
    m.run(100 * kMs);
    m.scanner.button(code, false);
    m.run(200 * kMs);
}

bool hardReset(k2::Machine& m) {
    m.run(3000 * kMs);
    press(m, 0x0D);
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
    press(*m, 0x0D);
    CHECK(hardReset(*m));
}
