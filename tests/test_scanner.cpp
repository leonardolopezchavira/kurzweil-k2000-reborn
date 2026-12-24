// The panel processor's serial messages (OS v1.0C ROM $B2E2-$B332, $1CF66-$1CF9A).
#include <vector>

#include "check.h"
#include "k2/scanner.h"

using Bytes = std::vector<uint8_t>;

namespace {

Bytes drain(k2::Scanner& s) {
    Bytes out;
    for (uint8_t b; s.next(b);) out.push_back(b);
    return out;
}

}  // namespace

TEST(scanner_power_up) {
    k2::Scanner s;
    CHECK(drain(s) == (Bytes{0xB1, 0x14, 0x45, 0xB1, 0x15, 0x14}));
}

TEST(scanner_button) {  // the third byte is $7F for both: the HARD RESET menu drops a release without it (ROM $770AA)
    k2::Scanner s;
    drain(s);
    s.button(0x0D, true);
    s.button(0x0D, false);
    CHECK(drain(s) == (Bytes{0x91, 0x0D, 0x7F, 0x81, 0x0D, 0x7F}));
}

TEST(scanner_wheel) {  // two bytes: $40 + clicks (ROM $1D310)
    k2::Scanner s;
    drain(s);
    s.wheel(-2);
    s.wheel(1);
    s.wheel(100);  // more than one message holds
    CHECK(drain(s) == (Bytes{0xD1, 0x3E, 0xD1, 0x41, 0xD1, 0x7F, 0xD1, 0x65}));
}

TEST(scanner_key) {
    k2::Scanner s;
    drain(s);
    s.key(0x3C, 0x64);
    s.key(0x3C, 0);
    CHECK(drain(s) == (Bytes{0x90, 0x3C, 0x64, 0x80, 0x3C, 0x40}));
}

TEST(scanner_full) {
    k2::Scanner s;
    drain(s);
    for (int i = 0; i < 400; ++i) s.button(uint8_t(i & 31), true);
    const Bytes b = drain(s);
    CHECK_EQ(b.size(), 341u * 3);
    for (size_t i = 0; i < b.size(); i += 3) CHECK(b[i] == 0x91 && b[i + 1] == ((i / 3) & 31) && b[i + 2] == 0x7F);
}

TEST(scanner_hears) {
    k2::Scanner s;
    for (int i = 0; i < 5000; ++i) s.fromOs(uint8_t(i * 7));
    const Bytes h = s.heard();
    CHECK_EQ(h.size(), 4096u);
    CHECK_EQ(h.front(), (904 * 7) & 0xFF);
    CHECK_EQ(h.back(), (4999 * 7) & 0xFF);
}

TEST(scanner_answers) {  // the OS repeats D2 00, B1 03 00, B1 03 7F every second until a B1 message comes (ROM $1556-$1586)
    k2::Scanner s;
    drain(s);
    for (uint8_t b : Bytes{0xD2, 0x00, 0xB1, 0x03, 0x00, 0x03, 0x7F}) s.fromOs(b);
    CHECK(drain(s) == (Bytes{0xB1, 0x14, 0x45, 0xB1, 0x15, 0x14}));
}
