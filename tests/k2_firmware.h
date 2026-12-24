#pragma once
// Reading the ROM folder (made by tools/get_roms.py), for the tests and k2emu.
#include <array>
#include <cstdio>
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
    return {readFile(dir + "/eng_hi.bin"), readFile(dir + "/eng_lo.bin"), readFile(dir + "/su_hi.bin"),
            readFile(dir + "/su_lo.bin"), readFile(dir + "/lcd_font.bin")};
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

#ifdef K2_ROM_DIR
#include "check.h"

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
#endif
