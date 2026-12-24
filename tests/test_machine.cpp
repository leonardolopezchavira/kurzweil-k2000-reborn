#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "check.h"
#include "k2_firmware.h"

namespace {

constexpr uint64_t kSecond = 16'000'000;

k2::Roms blankRoms() {
    k2::Roms r{std::vector<uint8_t>(0x80000), std::vector<uint8_t>(0x80000), std::vector<uint8_t>(0x20000),
               std::vector<uint8_t>(0x20000), std::vector<uint8_t>(1024), {}, std::vector<uint8_t>(0x10000)};
    for (auto& v : r.pcm) v.resize(0x100000);
    return r;
}

uint32_t read32(k2::Machine& m, uint32_t a) { return uint32_t(m.read16(a)) << 16 | m.read16(a + 2); }

}  // namespace

TEST(machine_rejects_short_rom) {
    std::string err;
    CHECK(k2::Machine::create(blankRoms(), err) != nullptr);
    k2::Roms r = blankRoms();
    r.engLo.pop_back();
    CHECK(k2::Machine::create(r, err) == nullptr);
    CHECK(err.find("eng_lo") != std::string::npos);
    r = blankRoms();
    r.font.clear();
    CHECK(k2::Machine::create(r, err) == nullptr);
    CHECK(err.find("lcd_font") != std::string::npos);
}

TEST(machine_map_and_swap) {
    auto m = firmwareMachine();
    if (!m) return;
    CHECK_EQ(read32(*m, 0), 0x00020000u);
    m->write16(0x100000, 0x1234);
    m->write16(0, 0xFFFF);  // ROM: ignored
    CHECK_EQ(m->read16(0), 0x0002);
    m->write8(0x7E0001, 0x30);
    CHECK_EQ(m->read16(0), 0x1234);
    CHECK_EQ(m->read8(1), 0x34);
    CHECK_EQ(read32(*m, 0x100000), 0x00020000u);
    m->write8(0x7E0001, 0x20);
    CHECK_EQ(m->read16(0), 0x0002);
}

TEST(machine_setup_rom) {
    auto m = firmwareMachine();
    if (!m) return;
    CHECK_EQ(read32(*m, 0x280000), 0x53524F4Du);  // "SROM"
}

TEST(machine_devices) {
    std::string err;
    auto m = k2::Machine::create(blankRoms(), err);
    m->powerOn();
    std::vector<k2::BusEvent> seen;
    m->onDevice = [&](const k2::BusEvent& e) { seen.push_back(e); };
    CHECK_EQ(m->read8(0x700003), 0x0B);          // LCD ready
    m->write16(0x5F0402, 0);
    CHECK_EQ(m->read16(0x5F0402), 0x0040);       // sound chips ready
    m->write16(0x600012, 0xBEEF);
    CHECK_EQ(m->read16(0x600012), 0xBEEF);
    CHECK_EQ(m->read16(0x680012), 0);
    CHECK_EQ(m->read8(0x720001), 0x80);          // floppy controller ready
    CHECK_EQ(m->read8(0x780009), 0);
    CHECK_EQ(m->read16(0xA00000), 0xFFFF);
    CHECK_EQ(seen.size(), 9u);
    CHECK(seen[3].write && seen[3].addr == 0x600012 && seen[3].value == 0xBEEF && seen[3].size == 2);
}

TEST(machine_fx_rom_missing) {
    std::string err;
    k2::Roms r = blankRoms();
    r.fx.clear();
    CHECK(k2::Machine::create(r, err) == nullptr);
    CHECK(err.find("fx.bin") != std::string::npos);
}

TEST(machine_ram_size) {
    std::string err;
    auto m = k2::Machine::create(blankRoms(), err);
    m->powerOn();
    m->write16(0x100000, 0x1234);
    const std::vector<uint8_t> before = m->ram();
    CHECK_EQ(before.size(), 0x42000);
    std::vector<uint8_t> ram(before.size() - 1, 0x55);
    CHECK(!m->setRam(ram));
    CHECK(!m->setRam(std::vector<uint8_t>(0x40000)));  // saved before the effects unit was built
    CHECK(m->ram() == before);
    ram.push_back(0x55);
    CHECK(m->setRam(ram));
    CHECK(m->ram() == ram);
    m->powerOn();
    const std::vector<uint8_t> after = m->ram();
    CHECK(std::equal(ram.begin(), ram.begin() + 0x40000, after.begin()));  // battery RAM survives power-on
}

TEST(machine_same_in_any_slices) {
    auto a = firmwareMachine(), b = firmwareMachine();
    if (!a) return;
    a->run(2 * kSecond);
    for (uint64_t i = 0; i < 2 * kSecond / 160; ++i) b->run(160);
    CHECK(a->clocks() >= 2 * kSecond);
    CHECK_EQ(a->clocks(), b->clocks());
    CHECK(a->ram() == b->ram());
    CHECK(a->screen() == b->screen());
}

TEST(machine_names_missing_pcm) {
    std::string err;
    k2::Roms r = blankRoms();
    r.pcm[3].clear();
    CHECK(k2::Machine::create(r, err) == nullptr);
    CHECK(err.find("pcm2l.bin") != std::string::npos);
}

TEST(machine_sample_clock) {
    auto m = firmwareMachine();
    if (!m) return;
    std::vector<double> out(48000 * 8);
    m->render(reinterpret_cast<double(*)[8]>(out.data()), 48000);
    CHECK(m->clocks() >= kSecond && m->clocks() < kSecond + 200);
    m->run(kSecond);  // a render counts as time that has passed
    CHECK(m->clocks() >= 2 * kSecond && m->clocks() < 2 * kSecond + 400);
}

TEST(machine_chip_windows) {
    std::string err;
    auto m = k2::Machine::create(blankRoms(), err);
    m->powerOn();
    m->write16(0x5F0012, 0x1234);
    CHECK_EQ(m->calvin.read(0x12), 0x1234);
    CHECK_EQ(m->read16(0x5F0012), 0x1234);
    m->write8(0x5F0013, 0x56);
    CHECK_EQ(m->calvin.read(0x12), 0x1256);
    m->write16(0x600302, 3);
    CHECK_EQ(m->hobbes.read(0, 0x302), 3);
    m->write16(0x6805FE, 0xABCD);  // the last word of the microcode
    CHECK_EQ(m->hobbes.read(1, 0x5FE), 0xABCD);
    CHECK_EQ(m->read16(0x6805FE), 0xABCD);
    CHECK_EQ(m->read16(0x680600), 0xFFFF);
}

TEST(machine_midi_whole_messages) {
    std::string err;
    auto m = k2::Machine::create(blankRoms(), err);
    m->powerOn();
    const std::vector<uint8_t> bytes(size_t(k2::Machine::kMidiQueue), 0xFE);
    CHECK(m->midi(bytes.data(), k2::Machine::kMidiQueue - 1));  // a dump of the whole memory fits
    CHECK(!m->midi(bytes.data(), 3));
    CHECK(m->midi(bytes.data(), 1));
    CHECK(!m->midi(bytes.data(), 1));
    m->powerOn();
    CHECK(m->midi(bytes.data(), k2::Machine::kMidiQueue));
}

TEST(machine_power_on_clears) {
    auto m = running();  // the OS has loaded the microcode
    if (!m) return;
    double out[100][8];
    const auto loud = [&] {
        m->render(out, 100);
        double top = 0;
        for (const auto& frame : out) top = std::max(top, std::fabs(frame[0]));
        return top;
    };
    CHECK(loud() == 0);
    const uint32_t words[][2] = {  // four gains of 1 and a looping sample
        {0x600004, 2}, {0x600014, 0}, {0x680004, 0x80}, {0x680006, 0}, {0x680014, 2}, {0x680016, 0x48}, {0x5F0012, 0x8000},
        {0x5F0006, 0xF000}, {0x5F0002, 0x1000}, {0x5F000A, 0x1000}, {0x5F0016, 1}};
    for (const auto& w : words) m->write16(w[0], uint16_t(w[1]));
    CHECK(loud() > 0);
    m->powerOn();
    CHECK(loud() == 0);
}
