// The part between the machine and an audio callback (src/app).
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "app/resampler.h"
#include "check.h"
#include "k2/output.h"
#include "k2_firmware.h"

namespace {

using Frame = std::array<double, 8>;
constexpr double kPi = 3.14159265358979323846;

double (*raw(std::vector<Frame>& v, size_t at = 0))[8] { return reinterpret_cast<double(*)[8]>(v.data() + at); }

// The input converted, taken out in pieces of the given size.
std::vector<Frame> converted(std::vector<Frame> in, double rate, int piece) {
    k2::app::Resampler r(rate);
    std::vector<Frame> out;
    for (size_t used = 0;;) {
        const int n = r.needed(piece);
        if (used + size_t(n) > in.size()) return out;
        r.push(raw(in, used), n);
        used += size_t(n);
        out.resize(out.size() + size_t(piece));
        r.pull(raw(out, out.size() - size_t(piece)), piece);
    }
}

std::vector<Frame> noise(size_t frames) {
    std::vector<Frame> v(frames);
    uint32_t x = 1;
    for (Frame& f : v)
        for (double& y : f) y = double(int32_t(x = x * 1664525 + 1013904223)) / 2147483648.;
    return v;
}

bool same(const std::vector<Frame>& a, const std::vector<Frame>& b, size_t frames) {
    return a.size() >= frames && b.size() >= frames && !std::memcmp(a.data(), b.data(), frames * sizeof(Frame));
}

}  // namespace

TEST(resampler_same_rate) {
    CHECK_EQ(k2::app::Resampler(48000).delay(), 0.);
    const auto in = noise(5000);
    CHECK(same(converted(in, 48000, 100), in, 5000));
}

TEST(resampler_sine) {
    for (double rate : {44100., 88200., 96000., 192000.})
        for (double f : {1000., 15000.}) {
            std::vector<Frame> in(24000);
            for (size_t i = 0; i < in.size(); ++i)
                for (size_t c = 0; c < 8; ++c) in[i][c] = double(c + 1) / 8 * std::sin(2 * kPi * f * double(i) / 48000);
            const auto out = converted(in, rate, 64);
            for (size_t c : {0u, 7u}) {  // the best fitting sine, and what is left
                const size_t from = size_t(rate / 100), n = size_t(rate * .4);  // a whole number of waves
                double s = 0, k = 0, left = 0;
                for (size_t i = from; i < from + n; ++i) {
                    s += out[i][c] * std::sin(2 * kPi * f * double(i) / rate) * 2 / double(n);
                    k += out[i][c] * std::cos(2 * kPi * f * double(i) / rate) * 2 / double(n);
                }
                for (size_t i = from; i < from + n; ++i) {
                    const double w = 2 * kPi * f * double(i) / rate, d = out[i][c] - s * std::sin(w) - k * std::cos(w);
                    left += d * d * 2 / double(n);
                }
                const double level = std::hypot(s, k), want = double(c + 1) / 8;
                CHECK(std::abs(20 * std::log10(level / want)) < .05);
                CHECK(std::sqrt(left) < 1e-4 * want);
            }
        }
}

TEST(resampler_chunks) {
    for (double rate : {44100., 96000.}) {
        const auto in = noise(8000), one = converted(in, rate, 1);
        CHECK(one.size() > 7000);
        for (int piece : {7, 512}) CHECK(same(converted(in, rate, piece), one, 7000));
    }
}

TEST(resampler_delay) {
    for (double rate : {44100., 96000.}) {
        std::vector<Frame> in(2000);
        in[0][3] = 1;
        const auto out = converted(in, rate, 1);
        const auto peak = std::max_element(out.begin(), out.end(), [](const Frame& a, const Frame& b) { return a[3] < b[3]; });
        CHECK(std::abs(double(peak - out.begin()) - k2::app::Resampler(rate).delay() * rate / 48000) <= 1);
    }
}

TEST(pair_filter_is_output) {
    k2::PairFilter filter;
    k2::Output output;
    double worst = 0;
    for (Frame f : noise(48000)) {
        float mix[2];
        output.process(f.data(), mix);
        filter.process(f.data());
        for (size_t side = 0; side < 2; ++side) worst = std::max(worst, std::abs(f[side] + f[side + 2] + f[side + 4] + f[side + 6] - double(mix[side])));
    }
    CHECK(worst < 3e-7);  // the mix is a float
}
