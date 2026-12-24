#include "k2/lcd.h"

namespace k2 {

void Lcd::reset() {
    mem_.fill(0);
    data_[0] = data_[1] = read_ = 0;
    address_ = textHome_ = graphicHome_ = 0;
    textColumns_ = graphicColumns_ = 40;
    combine_ = display_ = 0;
    auto_ = 0;
    unknown_ = 0;
}

void Lcd::command(uint8_t c) {
    const uint16_t operand = uint16_t(data_[0] | data_[1] << 8);
    if (c == 0x24) address_ = operand;
    else if (c == 0x40) textHome_ = operand;
    else if (c == 0x41) textColumns_ = data_[0];
    else if (c == 0x42) graphicHome_ = operand;
    else if (c == 0x43) graphicColumns_ = data_[0];
    else if ((c & 0xF0) == 0x80) combine_ = c & 7;
    else if ((c & 0xF0) == 0x90) display_ = c & 15;
    else if (c == 0xB0) auto_ = 'w';
    else if (c == 0xB1) auto_ = 'r';
    else if (c == 0xB2 || c == 0xB3) auto_ = 0;
    else if (c >= 0xC0 && c <= 0xC5) {
        if (c & 1) read_ = at(address_);
        else at(address_) = data_[1];
        if (c < 0xC2) ++address_;
        else if (c < 0xC4) --address_;
    } else if (c != 0x21 && (c & 0xF8) != 0xA0) {  // cursor position and shape: accepted, not drawn
        ++unknown_;
    }
}

void Lcd::writeData(uint8_t v) {
    if (auto_ == 'w') {
        at(address_++) = v;
        return;
    }
    data_[0] = data_[1];
    data_[1] = v;
}

uint8_t Lcd::readData() { return auto_ == 'r' ? at(address_++) : read_; }

std::string Lcd::line(int row) const {
    std::string s(40, ' ');
    for (int x = 0; x < 40; ++x) {
        const uint8_t c = at(uint32_t(textHome_ + row * textColumns_ + x));
        s[size_t(x)] = c < 0x5F ? char(c + 0x20) : '?';
    }
    return s;
}

bool Lcd::pixel(int x, int y) const {
    const int cell = x / 6, bit = 5 - x % 6;
    const uint8_t c = at(uint32_t(textHome_ + y / 8 * textColumns_ + cell));
    const bool text = (font_[size_t((c & 127) * 8 + y % 8)] >> bit) & 1;
    const bool graphic = (at(uint32_t(graphicHome_ + y * graphicColumns_ + cell)) >> bit) & 1;
    if (!(display_ & 4)) return (display_ & 8) && graphic;
    if (!(display_ & 8)) return text;
    return combine_ == 1 ? text != graphic : combine_ == 3 ? text && graphic : text || graphic;
}

}  // namespace k2
