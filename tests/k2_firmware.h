#pragma once
// Reading the ROM folder (made by tools/get_roms.py), for the tests and k2emu.
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "k2/machine.h"

inline std::vector<uint8_t> readFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}

inline k2::Roms loadRoms(const std::string& dir) {
    k2::Roms r{readFile(dir + "/eng_hi.bin"), readFile(dir + "/eng_lo.bin"), readFile(dir + "/su_hi.bin"),
               readFile(dir + "/su_lo.bin"), readFile(dir + "/lcd_font.bin"), {}, readFile(dir + "/fx.bin")};
    for (size_t i = 0; i < 8; ++i) r.pcm[i] = readFile(dir + "/pcm" + char('1' + i / 2) + (i & 1 ? "l" : "h") + ".bin");
    return r;
}

inline std::vector<uint8_t> engineImage(const k2::Roms& r) {
    std::vector<uint8_t> v(r.engHi.size() + r.engLo.size());
    for (size_t i = 0; i < v.size() / 2; ++i) {
        v[2 * i] = r.engHi[i];
        v[2 * i + 1] = r.engLo[i];
    }
    return v;
}

inline uint32_t be16(const std::vector<uint8_t>& v, size_t p) { return uint32_t(v[p] << 8 | v[p + 1]); }

// The DSP program that the OS loads at boot: [chip * 32 + routine].
inline std::vector<std::array<uint32_t, 8>> romMicrocode(const k2::Roms& roms) {
    const std::vector<uint8_t> d = engineImage(roms);
    std::vector<std::array<uint32_t, 8>> out(64);
    for (size_t p = 0x43716; be16(d, p) != 0xFFFF; p += 36)
        for (size_t i = 0; i < 8; ++i)
            out[(be16(d, p) - 1) * 32 + be16(d, p + 2)][i] = be16(d, p + 4 + 4 * i) << 16 | be16(d, p + 6 + 4 * i);
    return out;
}

// How the four rows of a voice are wired: [algorithm 1..31][row] = {input bus, output bus}; input 6 = the row before.
inline std::vector<std::array<std::array<int, 2>, 4>> romAlgorithms(const k2::Roms& roms) {
    const std::vector<uint8_t> d = engineImage(roms);
    std::vector<std::array<std::array<int, 2>, 4>> out(32);
    size_t o = 0x4401A;
    for (int n = 0; n < 31; ++n, o += be16(d, o + 2)) {
        const size_t p = o + 4 + be16(d, o + 4) + 2;
        for (size_t q = p + 6; q < p + 30; q += 6) {
            const uint32_t slot = be16(d, q) / 8 - 1, bits = be16(d, q + 4);
            out[be16(d, o) & 255][slot] = {int(bits >> 4 & 7), int(bits >> 1 & 7)};
        }
    }
    return out;
}

#ifdef K2_ROM_DIR
#include "check.h"
#include "k2/buttons.h"

// A powered-on machine with the real ROMs, or null: "skip" when there are no ROM files at all, a failed test
// when some are missing or wrong.
inline std::unique_ptr<k2::Machine> firmwareMachine() {
    const k2::Roms roms = loadRoms(K2_ROM_DIR);
    if (roms.engHi.empty() && roms.engLo.empty() && roms.setupHi.empty() && roms.setupLo.empty() && roms.font.empty()) {
        std::printf("  skip: no ROMs in %s\n", K2_ROM_DIR);
        return nullptr;
    }
    std::string err;
    auto m = k2::Machine::create(roms, err);
    if (m) {
        m->powerOn();
    } else {
        std::printf("  FAIL %s\n", err.c_str());
        ++ens_test::failures();
    }
    return m;
}

using k2::Button;

constexpr uint64_t kMs = 16'000;

inline bool shows(const k2::Machine& m, const char* text) { return m.screen().find(text) != std::string::npos; }

// Runs until the program page has settled, 180 s of machine time at most; false if it never shows.
inline bool toProgramPage(k2::Machine& m) {
    for (int i = 0; i < 180; ++i) {
        m.run(1000 * kMs);
        if (!shows(m, "ProgramMode")) continue;
        m.run(1000 * kMs);
        return true;
    }
    return false;
}

inline void press(k2::Machine& m, k2::Button b) {
    const auto code = uint8_t(b);
    m.scanner.button(code, true);
    m.run(100 * kMs);
    m.scanner.button(code, false);
    m.run(200 * kMs);
}

inline bool hardReset(k2::Machine& m) {
    m.run(3000 * kMs);
    press(m, Button::Enter);
    return toProgramPage(m);
}

// Battery RAM right after a hard reset, made once; processes of one test run share it through the file K2_SAVED_RAM.
inline const std::vector<uint8_t>& savedRam() {
    static const std::vector<uint8_t> ram = [] {
        const char* file = std::getenv("K2_SAVED_RAM");
        std::vector<uint8_t> v = file ? readFile(file) : std::vector<uint8_t>{};
        if (!v.empty()) return v;
        auto m = firmwareMachine();
        if (m && hardReset(*m)) v = m->ram();
        if (file) std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char*>(v.data()), std::streamsize(v.size()));
        return v;
    }();
    return ram;
}

// A machine on its program page, started from saved battery RAM.
inline std::unique_ptr<k2::Machine> running() {
    auto m = firmwareMachine();
    if (!m) return m;
    CHECK(m->setRam(savedRam()));
    m->powerOn();
    m->run(4000 * kMs);
    CHECK(shows(*m, "ProgramMode"));
    return m;
}
#endif
