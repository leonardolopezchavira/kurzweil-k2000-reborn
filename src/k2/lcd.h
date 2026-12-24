#pragma once
// T6963C display controller with a 240 x 64 panel, 6 pixels to a cell: the part of it the K2000 uses.
// ponytail: no cursor drawing and no loadable characters; add them when a page shows it needs them.
#include <array>
#include <cstdint>
#include <string>

namespace k2 {

class Lcd {
public:
    explicit Lcd(const std::array<uint8_t, 1024>& font) : font_(font) { reset(); }  // 128 x 8 rows, bits 4..0
    void reset();
    uint8_t status() const { return 0x0B; }  // always ready
    void command(uint8_t c);
    void writeData(uint8_t v);
    uint8_t readData();
    std::string line(int row) const;  // text row 0..7 as 40 ASCII characters
    bool pixel(int x, int y) const;
    uint32_t unknownCommands() const { return unknown_; }

private:
    uint8_t& at(uint32_t addr) { return mem_[addr & 0x1FFF]; }
    uint8_t at(uint32_t addr) const { return mem_[addr & 0x1FFF]; }

    std::array<uint8_t, 1024> font_;
    std::array<uint8_t, 0x2000> mem_;
    uint8_t data_[2];  // the last two operands, oldest first
    uint8_t read_;
    uint16_t address_, textHome_, graphicHome_;
    uint8_t textColumns_, graphicColumns_, combine_, display_;
    char auto_;  // 'w', 'r' or 0
    uint32_t unknown_;
};

}  // namespace k2
