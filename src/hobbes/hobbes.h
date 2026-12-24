#pragma once
// The two "Hobbes" DSP chips: 24 voices of two rows on each. They run the microcode that the OS loads.
// Registers and routing: decode/NOTES.md (ROUTING, SOUND FROM THE OS).
#include <cstdint>

#include "hobbes/microcode.h"
#include "hobbes/translate.h"

namespace k2 {

class Hobbes {
public:
    static constexpr int kVoices = 24, kRamp = 480;  // kRamp: samples from one coefficient to the next
    Hobbes() { reset(); }
    void reset();
    void write(int chip, uint32_t offset, uint16_t v);  // offset 0..0x5FF, even
    uint16_t read(int chip, uint32_t offset) const { return words_[chip][offset >> 1]; }  // what was written
    // One 48 kHz sample. out: pairs A to D, left then right; full scale of one voice = 2^31.
    void sample(const int32_t in[kVoices], int64_t out[8]);
    bool translates = true;    // false: only the interpreter, to check the translation against
    int interpreted() const;   // connected voices whose program could not be translated
    int longest() const;       // operations in the longest program of a connected voice

private:
    struct Row {
        int32_t from, to, code;  // coefficient codes
        int step;
        int64_t state;
    };
    static int32_t glide(int32_t from, int32_t to, int step);
    bool connected(int n) const { return words_[1][n * 16 + 3] | words_[1][n * 16 + 11]; }
    void renew(int n);         // translates a voice again
    void voice(int n, int64_t in, int64_t out[8]);
    void interpret(int n, int64_t in, int64_t y[2], bool valid[2]);

    uint16_t words_[2][0x300];
    Step program_[2][32][8];
    Row rows_[2][2 * kVoices];
    VoiceProgram compact_[kVoices];
    bool stale_[kVoices], good_[kVoices];
};

}  // namespace k2
