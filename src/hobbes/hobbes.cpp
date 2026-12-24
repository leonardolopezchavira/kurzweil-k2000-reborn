#include "hobbes/hobbes.h"

#include <cstring>

namespace k2 {

void Hobbes::reset() {
    std::memset(words_, 0, sizeof words_);
    for (auto& chip : program_)
        for (auto& routine : chip)
            for (Step& s : routine) s = decodeStep(0);
    for (auto& chip : rows_)
        for (Row& r : chip) r = {0, 0, 0, kRamp, 0};
}

void Hobbes::write(int chip, uint32_t offset, uint16_t v) {
    words_[chip][offset >> 1] = v;
    if (offset >= 0x400) {
        const uint32_t i = (offset - 0x400) >> 1;
        program_[chip][i >> 3][i & 7] = decodeStep(uint32_t(words_[chip][0x300 >> 1] & 0x3F) << 16 | v);
    } else if (offset < 0x300) {
        Row& r = rows_[chip][offset >> 4];
        switch (offset & 15) {
            case 0: r = {r.code, unwrapCode(v), r.code, 0, r.state}; break;
            case 2: r.from = r.to = r.code = unwrapCode(v); r.step = kRamp; break;
            case 4: r.state = 0; break;  // inferred: oscillators start at phase 0 with the note
        }
    }
}

// The way from one coefficient to the next. The chip's own is not known: the OS writes averages of the raw codes
// between its 20 ms ticks, so a straight line in codes is the likely one.
int32_t Hobbes::glide(int32_t from, int32_t to, int step) { return from + int32_t(int64_t(to - from) * step / kRamp); }

void Hobbes::sample(const int32_t in[kVoices], int64_t out[8]) {
    std::memset(out, 0, 8 * sizeof *out);
    for (int n = 0; n < kVoices; ++n)
        if (words_[1][n * 16 + 3] | words_[1][n * 16 + 11]) voice(n, in[n], out);  // connected to an output
}

void Hobbes::voice(int n, int64_t in, int64_t out[8]) {
    struct { bool valid; int bus; int64_t value; } wrote[4];
    int64_t previous = 0;
    RowRegs regs;
    for (int k = 0; k < 4; ++k) {
        const int chip = k >> 1, index = 2 * n + (k & 1);
        Row& row = rows_[chip][index];
        Row& partner = rows_[chip][index ^ 1];
        if (row.step < kRamp) row.code = glide(row.from, row.to, ++row.step);
        const uint16_t* reg = &words_[chip][index * 8];
        const int config = reg[2], bus = config >> 4 & 7;

        int64_t main = bus == n % 3 * 2 ? in : 0;
        if (bus == 6) main = previous;
        else
            for (int m = 0; m < k; ++m)  // a write comes too late for the next row of the same chip
                if (wrote[m].valid && wrote[m].bus == bus && (m < k - 1 || m >> 1 < chip)) main = wrote[m].value;

        if (!(k & 1)) regs = RowRegs{};
        int64_t y = 0;
        const bool valid = runRow(program_[chip][config >> 10 & 31], regs, main >> (config >> 8 & 3), previous,
                                  row.state, partner.state, row.code, y);
        wrote[k] = {valid, config >> 1 & 7, y};
        if (!valid) continue;
        previous = y;
        if (chip && reg[3]) {
            const int w = reg[3], less = w & 7, gain = w >> 4 & 7, pair = w >> 6 & 6;
            out[pair] += y * 16 >> (gain + (w & 8 ? 0 : less));
            out[pair + 1] += y * 16 >> (gain + (w & 8 ? less : 0));
        }
    }
}

}  // namespace k2
