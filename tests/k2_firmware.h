#pragma once
// Reading the ROM folder (made by tools/get_roms.py), for the tests and k2emu.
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
