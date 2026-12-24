#pragma once
// Imitation of the panel processor (Mitsubishi M37450, its program is not dumped): what it sends to the OS.
#include <array>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace k2 {

class Scanner {
public:
    Scanner() { reset(); }
    void reset();                          // queues the power-up messages
    void button(uint8_t code, bool down);
    void wheel(int clicks);                // positive = clockwise
    void key(uint8_t note, uint8_t vel);   // velocity 0 = key up
    bool next(uint8_t& byte);              // next byte for the OS
    void fromOs(uint8_t byte);
    std::vector<uint8_t> heard() const;    // the last 4096 bytes from the OS, effects SysEx included

private:
    void report();  // battery and version
    void send(std::initializer_list<uint8_t> message);  // a message that doesn't fit is dropped whole

    std::array<uint8_t, 1024> queue_{};
    std::array<uint8_t, 4096> heard_{};
    uint32_t in_, out_, heardCount_;
    uint8_t last_;  // the previous byte from the OS
};

}  // namespace k2
