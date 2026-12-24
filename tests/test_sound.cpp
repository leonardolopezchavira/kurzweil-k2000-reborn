// OS v1.0C playing its factory programs through the emulated sound chips.
#include <algorithm>
#include <cmath>
#include <vector>

#include "check.h"
#include "hobbes_ref.h"
#include "k2/output.h"
#include "k2_firmware.h"

namespace {

using Frame = std::array<int64_t, 8>;

std::vector<Frame> render(k2::Machine& m, double seconds, int block = 4096) {
    std::vector<Frame> v(size_t(seconds * 48000));
    for (size_t i = 0; i < v.size(); i += size_t(block))
        m.render(reinterpret_cast<int64_t(*)[8]>(v.data() + i), int(std::min(size_t(block), v.size() - i)));
    return v;
}

std::vector<std::array<float, 2>> mix(const std::vector<Frame>& v) {
    k2::Output o;
    std::vector<std::array<float, 2>> out(v.size());
    for (size_t i = 0; i < v.size(); ++i) o.process(v[i].data(), out[i].data());
    return out;
}

double rms(const std::vector<std::array<float, 2>>& v, int side, double from, double to) {
    double sum = 0;
    const auto a = size_t(from * 48000), b = std::min(size_t(to * 48000), v.size());
    for (size_t i = a; i < b; ++i) sum += double(v[i][size_t(side)]) * v[i][size_t(side)];
    return std::sqrt(sum / double(b - a));
}

void send(k2::Machine& m, std::initializer_list<int> bytes) {
    std::vector<uint8_t> v;
    for (int b : bytes) v.push_back(uint8_t(b));
    CHECK(m.midi(v.data(), int(v.size())));
}

void choose(k2::Machine& m, int program) {
    send(m, {0xB0, 0, program / 100, 0xB0, 32, program / 100, 0xC0, program % 100});
    m.run(1000 * kMs);
}

std::unique_ptr<k2::Machine> playing(int program) {
    auto m = running();
    if (m) choose(*m, program);
    return m;
}

uint64_t hashOf(const std::vector<Frame>& v) {
    Fnv f;
    for (const Frame& x : v)
        for (int64_t y : x) f.add(y);
    return f.h;
}

}  // namespace

TEST(snd_note_sounds_and_ends) {
    auto m = playing(98);
    if (!m) return;
    send(*m, {0x90, 60, 100});
    const auto on = mix(render(*m, 1));
    CHECK(rms(on, 0, .5, 1) > .01 && rms(on, 1, .5, 1) > .01);
    send(*m, {0x80, 60, 64});
    const auto off = mix(render(*m, 5.5));
    CHECK(rms(off, 0, 5, 5.5) < 1e-4 && rms(off, 1, 5, 5.5) < 1e-4);
}

TEST(snd_pitch) {
    auto m = playing(31);
    if (!m) return;
    send(*m, {0x90, 69, 100});
    const auto v = mix(render(*m, 1));
    double best = 0, at = 0;
    for (int f = 100; f < 3000; ++f) {
        double re = 0, im = 0;
        for (size_t i = 4800; i < v.size(); i += 4) {
            const double p = 2 * 3.14159265358979 * f * double(i) / 48000;
            re += double(v[i][0]) * std::cos(p);
            im += double(v[i][0]) * std::sin(p);
        }
        if (re * re + im * im > best) best = re * re + im * im, at = f;
    }
    if (at < 435 || at > 445) std::printf("  strongest at %.0f Hz\n", at);
    CHECK(at >= 435 && at <= 445);
}

TEST(snd_stereo) {
    auto m = playing(84);
    if (!m) return;
    send(*m, {0x90, 60, 100});
    const auto v = mix(render(*m, 2));
    int crossings = 0;
    bool left = false;
    for (int i = 1; i < 40; ++i) {
        const bool now = rms(v, 0, i * .05, i * .05 + .05) > rms(v, 1, i * .05, i * .05 + .05);
        crossings += i > 1 && now != left;
        left = now;
    }
    CHECK(crossings >= 2);
    auto n = playing(98);
    send(*n, {0x90, 60, 100});
    for (const Frame& x : render(*n, 1)) CHECK_EQ(x[0], x[1]);
}

TEST(snd_block_size) {
    uint64_t seen[3];
    int i = 0;
    for (int block : {1, 64, 4096}) {
        auto m = playing(84);
        if (!m) return;
        send(*m, {0x90, 60, 100});
        seen[i++] = hashOf(render(*m, 1, block));
    }
    CHECK(seen[0] == seen[1] && seen[1] == seen[2]);
}

TEST(snd_too_many_notes) {
    auto m = playing(98);
    if (!m) return;
    for (int k = 40; k < 80; ++k) send(*m, {0x90, k, 100});
    CHECK(rms(mix(render(*m, 1)), 0, .5, 1) > .01);
    for (int k = 40; k < 80; ++k) send(*m, {0x80, k, 64});
    CHECK(rms(mix(render(*m, 8)), 0, 7.5, 8) < 1e-4);
    send(*m, {0x90, 60, 100});
    CHECK(rms(mix(render(*m, 1)), 0, .5, 1) > .01);
}

TEST(snd_broken_midi) {
    auto m = playing(98);
    if (!m) return;
    const auto silentThenPlays = [&] {
        CHECK(rms(mix(render(*m, 1)), 0, 0, 1) < 1e-4);  // or the check below would hear something else
        send(*m, {0x90, 60, 100});
        CHECK(rms(mix(render(*m, 1)), 0, .5, 1) > .01);
        send(*m, {0x80, 60, 64});
        m->run(5000 * kMs);
    };
    send(*m, {60, 100, 3, 0x90, 60});  // stray data, half a note
    silentThenPlays();
    std::vector<uint8_t> endless(1000, 0x11);  // SysEx without an end
    endless[0] = 0xF0;
    CHECK(m->midi(endless.data(), 1000));
    silentThenPlays();
    Draws draw;
    for (uint8_t& b : endless) b = uint8_t(uint32_t(draw.next()) >> 24);  // leaves notes on
    CHECK(m->midi(endless.data(), 1000));
    m->run(2000 * kMs);
    m->powerOn();
    m->run(3000 * kMs);
    choose(*m, 98);
    silentThenPlays();
}

TEST(snd_hash) {  // changes only with the sound; the same on every compiler
    const struct { int program; uint64_t hash; } known[] = {{98, 0x2D78A94D6B1CB2ED}, {84, 0x101B0C214E43A205}};
    for (const auto& k : known) {
        auto m = playing(k.program);
        if (!m) return;
        send(*m, {0x90, 60, 100});
        const uint64_t h = hashOf(render(*m, 1));
        if (h != k.hash) std::printf("  FAIL program %d: hash 0x%016llX\n", k.program, static_cast<unsigned long long>(h));
        CHECK(h == k.hash);
    }
}
