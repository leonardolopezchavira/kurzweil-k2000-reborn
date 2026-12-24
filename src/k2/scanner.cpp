#include "k2/scanner.h"

#include <algorithm>
#include <cstdlib>

namespace k2 {

void Scanner::reset() {
    in_ = out_ = heardCount_ = 0;
    last_ = 0;
    report();
}

void Scanner::report() {
    send(0xB1, 0x14, 0x45);  // battery 4.5 V
    send(0xB1, 0x15, 0x14);  // scanner version $14; the OS wants more than $11
}

void Scanner::send(uint8_t a, uint8_t b, uint8_t c) {
    if (in_ - out_ + 3 > queue_.size()) return;
    for (uint8_t v : {a, b, c}) queue_[in_++ % queue_.size()] = v;
}

void Scanner::button(uint8_t code, bool down) { send(down ? 0x91 : 0x81, code, 0x7F); }

void Scanner::wheel(int clicks) {
    for (int i = std::abs(clicks); i > 0; --i) send(0xD1, 0x00, clicks > 0 ? 0x7F : 0x00);
}

void Scanner::key(uint8_t note, uint8_t vel) { send(vel ? 0x90 : 0x80, note, vel ? vel : 0x40); }

bool Scanner::next(uint8_t& byte) {
    if (in_ == out_) return false;
    byte = queue_[out_++ % queue_.size()];
    return true;
}

void Scanner::fromOs(uint8_t byte) {
    heard_[heardCount_++ % heard_.size()] = byte;
    if (last_ == 0xD2 && byte == 0x00) report();
    last_ = byte;
}

std::vector<uint8_t> Scanner::heard() const {
    const uint32_t n = std::min(heardCount_, uint32_t(heard_.size()));
    std::vector<uint8_t> v(n);
    for (uint32_t i = 0; i < n; ++i) v[i] = heard_[(heardCount_ - n + i) % heard_.size()];
    return v;
}

}  // namespace k2
