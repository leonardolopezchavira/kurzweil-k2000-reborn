#include "calvin/calvin.h"

#include <algorithm>
#include <cmath>

namespace k2 {

namespace {

constexpr int kTaps = 16, kPhases = 512, kCoefBits = 24;

double bessel0(double x) {  // the series; the same digits on every compiler
    double term = 1, sum = 1;
    for (int k = 1; k < 60; ++k) sum += term *= x * x / (4. * k * k);
    return sum;
}

// A windowed sinc, one row per fraction of a word. The chip's own filter is not known; this one is as clean as the
// recordings (NOTES.md, SAMPLE PLAYBACK). Whole numbers, so that every compiler gives the same sound.
std::vector<int32_t> makeFilter() {
    constexpr double pi = 3.14159265358979323846;
    std::vector<int32_t> table;
    for (int q = 0; q <= kPhases; ++q) {
        double h[kTaps], sum = 0;
        for (int k = 0; k < kTaps; ++k) {
            const double d = double(q) / kPhases - (k + 1 - kTaps / 2);
            const double x = 2 * d / kTaps;
            h[k] = (d == 0 ? 1 : std::sin(pi * d) / (pi * d)) * bessel0(8 * std::sqrt(std::max(0., 1 - x * x)));
            sum += h[k];
        }
        for (double v : h) table.push_back(int32_t(std::lround(v / sum * (1 << kCoefBits))));
    }
    return table;
}

}  // namespace

Calvin::Calvin(std::vector<int16_t> rom) : rom_(std::move(rom)), filter_(makeFilter()), words_(0x8000) { reset(); }

void Calvin::reset() {
    std::fill(words_.begin(), words_.end(), uint16_t(0));
    for (Voice& v : voices_) v = Voice{};
    unsupported_ = 0;
}

uint16_t Calvin::read(uint32_t offset) const {
    return offset == 0x402 ? uint16_t(words_[offset >> 1] | 0x40) : words_[offset >> 1];
}

void Calvin::write(uint32_t offset, uint16_t value) {
    words_[offset >> 1] = value;
    if (offset >= kVoices * 32) return;
    Voice& v = voices_[offset >> 5];
    if ((offset & 31) == 0x12) {  // 1.15; glides while the voice runs. The chip's own way there is not known
        v.from = v.rate;
        v.to = int64_t(value) << 17;
        v.step = 0;
        if (!v.running) {
            v.rate = v.to;
            v.step = kRamp;
        }
    } else if ((offset & 31) == 0x16) {
        const bool run = value & 1;
        if (run && !v.running) begin(v, &words_[offset >> 5 << 4]);
        v.running = run;
    }
}

void Calvin::begin(Voice& v, const uint16_t* reg) {
    const auto address = [reg](int i) { return uint32_t(reg[i]) << 16 | reg[i + 1]; };
    v.loop = address(0);
    v.end = address(2);
    v.start = address(4);
    v.position = uint64_t(v.start) << 32;
    v.looped = false;
    const int mode = reg[11] >> 1 & 3;  // ponytail: reverse, bidirectional and noise are silent until stage 3
    if (mode) ++unsupported_;
    v.sounding = !mode && v.end < rom_.size() && v.loop <= v.end && v.start <= v.end;
}

int32_t Calvin::interpolate(const Voice& v) const {
    const int64_t at = int64_t(v.position >> 32) - (kTaps / 2 - 1);
    const int64_t loop = v.loop, end = v.end, first = v.looped ? loop : std::min(v.loop, v.start);
    const uint32_t fraction = uint32_t(v.position);
    const int32_t* row = &filter_[size_t(fraction >> 23) * kTaps];
    const int64_t blend = fraction & 0x7FFFFF;
    int64_t sum = 0;
    for (int k = 0; k < kTaps; ++k) {
        int64_t i = at + k;
        if (i > end) i = loop + (i - loop) % (end - loop + 1);
        else if (i < first) i = v.looped ? end - (end - i) % (end - loop + 1) : first;
        sum += (row[k] + ((row[k + kTaps] - row[k]) * blend >> 23)) * rom_[size_t(i)];
    }
    // 16-bit words to 2^31 full scale, less 6 dB: the level into the DSP that fits the recordings (NOTES.md)
    return int32_t(std::clamp<int64_t>(sum >> (kCoefBits - 15), INT32_MIN, INT32_MAX));
}

void Calvin::sample(int32_t out[kVoices]) {
    for (int n = 0; n < kVoices; ++n) {
        Voice& v = voices_[n];
        out[n] = 0;
        if (!v.running || !v.sounding) continue;
        out[n] = interpolate(v);
        if (v.step < kRamp) v.rate = v.from + (v.to - v.from) * ++v.step / kRamp;
        v.position += uint64_t(v.rate);
        while ((v.position >> 32) > v.end) {
            v.position -= uint64_t(v.end - v.loop + 1) << 32;
            v.looped = true;
        }
    }
}

}  // namespace k2
