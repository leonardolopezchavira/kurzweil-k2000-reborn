#include "check.h"
#include "k2_firmware.h"

namespace {

constexpr uint64_t kSecond = 16'000'000;

k2::Roms blankRoms() {
    return {std::vector<uint8_t>(0x80000), std::vector<uint8_t>(0x80000), std::vector<uint8_t>(0x20000),
            std::vector<uint8_t>(0x20000), std::vector<uint8_t>(1024)};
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

TEST(machine_ram_size) {
    std::string err;
    auto m = k2::Machine::create(blankRoms(), err);
    m->powerOn();
    m->write16(0x100000, 0x1234);
    const std::vector<uint8_t> before = m->ram();
    std::vector<uint8_t> ram(before.size() - 1, 0x55);
    CHECK(!m->setRam(ram));
    CHECK(m->ram() == before);
    ram.push_back(0x55);
    CHECK(m->setRam(ram));
    m->powerOn();
    CHECK(m->ram() == ram);  // battery RAM survives power-on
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
