#pragma once
// The main mix: pairs A to D added, then the output stage that takes constant offsets away: two 2.3 Hz highpasses,
// measured in a recording (decode/NOTES.md, "Offsets and the output stage"). Where they sit in the K2000 is not known.
#include <cmath>
#include <cstdint>

namespace k2 {

class Output {
public:
    void process(const int64_t in[8], float out[2]) {  // 1.0 = full scale of one voice; not clipped
        for (int side = 0; side < 2; ++side) {
            double x = double(in[side] + in[side + 2] + in[side + 4] + in[side + 6]) / 2147483648.;
            for (Stage& s : stage_[side]) {
                s.y = gain_ * (x - s.x) + pole_ * s.y;
                s.x = x;
                x = s.y;
            }
            out[side] = float(x);
        }
    }

private:
    struct Stage {
        double x = 0, y = 0;
    } stage_[2][2];
    double k_ = std::tan(3.14159265358979323846 * 2.3 / 48000), gain_ = 1 / (1 + k_), pole_ = (1 - k_) / (1 + k_);
};

}  // namespace k2
