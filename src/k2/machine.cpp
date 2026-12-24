#include "k2/machine.h"

#include <algorithm>

namespace k2 {

namespace {

constexpr size_t kEngineHalf = 0x80000, kSetupHalf = 0x20000, kFont = 1024;
constexpr size_t kRamSize = 0x40000;         // 256 KB, repeating within its block
constexpr uint64_t kSerialByte = 5120;       // clocks per byte at 31,250 baud
constexpr int kScannerChannel = 1;

std::vector<uint8_t> interleave(const std::vector<uint8_t>& hi, const std::vector<uint8_t>& lo) {
    std::vector<uint8_t> v(hi.size() * 2);
    for (size_t i = 0; i < hi.size(); ++i) {
        v[2 * i] = hi[i];
        v[2 * i + 1] = lo[i];
    }
    return v;
}

std::array<uint8_t, 1024> fontArray(const std::vector<uint8_t>& v) {
    std::array<uint8_t, 1024> a{};
    std::copy(v.begin(), v.end(), a.begin());
    return a;
}

}  // namespace

std::unique_ptr<Machine> Machine::create(const Roms& r, std::string& err) {
    const struct { const char* name; const std::vector<uint8_t>& data; size_t size; } files[] = {
        {"eng_hi.bin", r.engHi, kEngineHalf}, {"eng_lo.bin", r.engLo, kEngineHalf},
        {"su_hi.bin", r.setupHi, kSetupHalf}, {"su_lo.bin", r.setupLo, kSetupHalf},
        {"lcd_font.bin", r.font, kFont}};
    for (const auto& f : files)
        if (f.data.size() != f.size) {
            err = std::string(f.name) + ": " + (f.data.empty() ? "missing or empty" : std::to_string(f.data.size()) + " bytes") +
                  ", expected " + std::to_string(f.size) + " bytes";
            return nullptr;
        }
    return std::unique_ptr<Machine>(new Machine(r));
}

Machine::Machine(const Roms& r)
    : lcd(fontArray(r.font)), cpu(*this), engine_(interleave(r.engHi, r.engLo)),
      setup_(interleave(r.setupHi, r.setupLo)), ram_(kRamSize), soundControl_(0x8000), sound1_(0x200), sound2_(0x200) {}

void Machine::powerOn() {
    io_.reset();
    lcd.reset();
    scanner.reset();
    for (auto* v : {&soundControl_, &sound1_, &sound2_}) std::fill(v->begin(), v->end(), uint16_t(0));
    latch_ = 0;
    clock_ = target_ = nextScannerByte_ = 0;
    scannerHas_ = false;
    cpu.reset();
}

bool Machine::setRam(const std::vector<uint8_t>& ram) {
    if (ram.size() != ram_.size()) return false;
    ram_ = ram;
    return true;
}

std::string Machine::screen() const {
    std::string s;
    for (int row = 0; row < 8; ++row) s += lcd.line(row) + "\n";
    return s;
}

void Machine::run(uint64_t clocks) {
    target_ += clocks;
    while (clock_ < target_) {
        cpu.setIpl(io_.ipl());
        const int used = cpu.step();
        clock_ += uint64_t(used);
        io_.advance(used);
        serve();
    }
}

void Machine::serve() {
    int channel;
    uint8_t byte;
    while (io_.transmitted(channel, byte))
        if (channel == kScannerChannel) scanner.fromOs(byte);
    if (clock_ < nextScannerByte_) return;
    if (!scannerHas_) scannerHas_ = scanner.next(scannerByte_);
    if (scannerHas_ && io_.receive(kScannerChannel, scannerByte_)) {
        scannerHas_ = false;
        nextScannerByte_ = clock_ + kSerialByte;
    }
}

uint8_t* Machine::memory(uint32_t addr, bool write) {
    if (addr < 0x200000) {
        const bool block1 = addr >= 0x100000, swapped = (latch_ & 0x10) != 0;
        if (block1 != swapped) return &ram_[addr & (kRamSize - 1)];
        return write ? nullptr : &engine_[addr & 0xFFFFF];
    }
    if (!write && addr >= 0x280000 && addr < 0x280000 + setup_.size()) return &setup_[addr - 0x280000];
    return nullptr;
}

uint8_t Machine::read8(uint32_t addr) {
    if (const uint8_t* p = memory(addr, false)) return *p;
    return uint8_t(access(addr, 1, false, 0));
}

uint16_t Machine::read16(uint32_t addr) {
    if (const uint8_t* p = memory(addr, false)) return uint16_t(p[0] << 8 | p[1]);
    return access(addr, 2, false, 0);
}

void Machine::write8(uint32_t addr, uint8_t v) {
    if (uint8_t* p = memory(addr, true)) *p = v;
    else access(addr, 1, true, v);
}

void Machine::write16(uint32_t addr, uint16_t v) {
    if (uint8_t* p = memory(addr, true)) {
        p[0] = uint8_t(v >> 8);
        p[1] = uint8_t(v);
    } else {
        access(addr, 2, true, v);
    }
}

uint16_t Machine::access(uint32_t addr, int size, bool write, uint16_t v) {
    const uint16_t result = device(addr, size, write, v);
    if (onDevice) onDevice({clock_, cpu.instructionAddress(), addr, write ? v : result, uint8_t(size), write});
    return result;
}

// Reads return the value; writes return 0.
uint16_t Machine::device(uint32_t addr, int size, bool write, uint16_t v) {
    if (addr - io_.base() < 0x400) {
        const uint32_t o = addr - io_.base();
        if (!write) return size == 1 ? io_.read8(o) : io_.read16(o);
        if (size == 1) io_.write8(o, uint8_t(v));
        else io_.write16(o, v);
        return 0;
    }
    std::vector<uint16_t>* words = addr >> 16 == 0x5F ? &soundControl_
                                   : addr - 0x600000 < 0x400 ? &sound1_
                                   : addr - 0x680000 < 0x400 ? &sound2_ : nullptr;
    if (words) {
        uint16_t& w = (*words)[(addr & (words->size() * 2 - 1)) >> 1];
        if (write) {
            w = size == 2 ? v : addr & 1 ? uint16_t((w & 0xFF00) | v) : uint16_t((w & 0xFF) | v << 8);
            return 0;
        }
        const uint16_t r = addr >> 1 == 0x5F0402 >> 1 ? w | 0x40 : w;  // bit 6: the chips are ready
        return size == 2 ? r : addr & 1 ? r & 0xFF : r >> 8;
    }
    // The rest are byte devices on the odd addresses.
    switch (size == 2 ? addr | 1 : addr) {
        case 0x700001:
            if (!write) return lcd.readData();
            lcd.writeData(uint8_t(v));
            return 0;
        case 0x700003:
            if (!write) return lcd.status();
            lcd.command(uint8_t(v));
            return 0;
        case 0x7E0001:
            if (write) latch_ = uint8_t(v);
            return latch_;
        case 0x720001: return 0x80;  // floppy controller: ready, no drive answers yet
    }
    if (addr >= 0x720000 && addr < 0x7E0000) return 0;
    return size == 2 ? 0xFFFF : 0xFF;
}

}  // namespace k2
