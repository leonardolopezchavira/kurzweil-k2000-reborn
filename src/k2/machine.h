#pragma once
// The K2000 around the CPU: memory map, clocking and wiring. No file access and no allocation while running.
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "calvin/calvin.h"
#include "hobbes/hobbes.h"
#include "k2/lcd.h"
#include "k2/scanner.h"
#include "k2/tmp68301.h"
#include "m68k/m68k.h"

namespace k2 {

struct Roms {
    std::vector<uint8_t> engHi, engLo, setupHi, setupLo, font;
    std::array<std::vector<uint8_t>, 8> pcm;  // sample ROMs: 1 high, 1 low, 2 high, ... 4 low
};

struct BusEvent {
    uint64_t cycle;
    uint32_t pc, addr;
    uint16_t value;
    uint8_t size;
    bool write;
};

class Machine : public ens::m68k::Bus {
public:
    static std::unique_ptr<Machine> create(const Roms& roms, std::string& err);  // null: err names the wrong file
    void powerOn();             // battery RAM is kept
    void run(uint64_t clocks);  // whole instructions; the overshoot counts toward the next call; no sound
    void render(int64_t (*out)[8], int frames);  // runs until that many 48 kHz samples are made: see Hobbes::sample
    bool midi(const uint8_t* bytes, int count);  // for MIDI In; queued whole, or false and nothing
    uint64_t clocks() const { return clock_; }
    std::string screen() const;  // 8 lines of 40 characters
    const std::vector<uint8_t>& ram() const { return ram_; }
    bool setRam(const std::vector<uint8_t>& ram);  // false, and nothing changes, on a wrong size

    Scanner scanner;
    Lcd lcd;
    Calvin calvin;
    Hobbes hobbes;
    ens::m68k::Cpu cpu;
    std::function<void(const BusEvent&)> onDevice;  // every access outside ROM and RAM

    uint8_t read8(uint32_t addr) override;
    uint16_t read16(uint32_t addr) override;
    void write8(uint32_t addr, uint8_t v) override;
    void write16(uint32_t addr, uint16_t v) override;
    int interruptAcknowledge(int level) override { return io_.acknowledge(level); }

private:
    explicit Machine(const Roms& roms);
    uint8_t* memory(uint32_t addr, bool write);  // the byte in ROM or RAM, or null
    uint16_t device(uint32_t addr, int size, bool write, uint16_t v);
    uint16_t access(uint32_t addr, int size, bool write, uint16_t v);
    void step();   // one instruction
    void serve();  // moves bytes between the 68301, the scanner and MIDI In
    bool sampleDue() const { return (made_ + 1) * 1000 <= clock_ * 3; }  // 16 MHz / 48 kHz
    void makeSample(int64_t out[8]);

    Tmp68301 io_;
    std::vector<uint8_t> engine_, setup_, ram_;
    uint8_t latch_ = 0;  // $7E0001; bit 4 swaps ROM and RAM
    uint64_t clock_ = 0, target_ = 0, nextScannerByte_ = 0, nextMidiByte_ = 0;
    uint64_t made_ = 0;  // samples since power-on
    std::array<uint8_t, 1024> midi_{};
    uint32_t midiIn_ = 0, midiOut_ = 0;
    uint8_t scannerByte_ = 0;
    bool scannerHas_ = false;
};

}  // namespace k2
