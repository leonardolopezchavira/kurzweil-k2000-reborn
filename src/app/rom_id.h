#pragma once
// Which of the K2000's ROMs a file is, whatever its name.
#include <cstdint>
#include <string>
#include <vector>

#include "k2/machine.h"

namespace k2::app {

inline constexpr const char* kRomNames[] = {"eng_hi", "eng_lo", "su_hi", "su_lo", "lcd_font", "pcm1h", "pcm1l",
                                            "pcm2h", "pcm2l", "pcm3h", "pcm3l", "pcm4h", "pcm4l", "fx"};
const char* romName(const std::vector<uint8_t>& file);  // by size and content; null: none of them (OS v1.0C)
std::vector<uint8_t>* romSlot(Roms& roms, const std::string& name);  // where it goes

}  // namespace k2::app
