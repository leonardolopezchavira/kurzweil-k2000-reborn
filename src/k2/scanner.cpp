#include "k2/scanner.h"

#include <algorithm>

namespace k2 {

void Scanner::reset() {
    in_ = out_ = heardCount_ = 0;
    last_ = status_ = volume_[0] = volume_[1] = 0;
    number_ = 0xFF;
    report();
}

void Scanner::report() {
    send({0xB1, 0x14, 0x45});  // battery 4.5 V
    send({0xB1, 0x15, 0x14});  // scanner version $14; the OS wants more than $11
}

void Scanner::send(std::initializer_list<uint8_t> message) {
    if (in_ - out_ + message.size() > queue_.size()) return;
    for (uint8_t v : message) queue_[in_++ % queue_.size()] = v;
}

void Scanner::button(uint8_t code, bool down) { send({uint8_t(down ? 0x91 : 0x81), code, 0x7F}); }

void Scanner::wheel(int clicks) {
    while (clicks) {
        const int n = std::clamp(clicks, -64, 63);
        send({0xD1, uint8_t(0x40 + n)});
        clicks -= n;
    }
}

void Scanner::key(uint8_t note, uint8_t vel) { send({uint8_t(vel ? 0x90 : 0x80), note, uint8_t(vel ? vel : 0x40)}); }

bool Scanner::next(uint8_t& byte) {
    if (in_ == out_) return false;
    byte = queue_[out_++ % queue_.size()];
    return true;
}

void Scanner::fromOs(uint8_t byte) {
    heard_[heardCount_++ % heard_.size()] = byte;
    if (last_ == 0xD2 && byte == 0x00) report();
    last_ = byte;
    if (byte & 0x80) {
        status_ = byte;
        number_ = 0xFF;
    } else if (status_ == 0xB1 && number_ == 0xFF) {
        number_ = byte;
    } else if (status_ == 0xB1) {  // controller 1: effect, 2: dry
        if (number_ == 1 || number_ == 2) volume_[number_ - 1] = byte;
        number_ = 0xFF;
    }
}

std::vector<uint8_t> Scanner::heard() const {
    const uint32_t n = std::min(heardCount_, uint32_t(heard_.size()));
    std::vector<uint8_t> v(n);
    for (uint32_t i = 0; i < n; ++i) v[i] = heard_[(heardCount_ - n + i) % heard_.size()];
    return v;
}

}  // namespace k2
