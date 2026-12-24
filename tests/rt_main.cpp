// k2_rt_tests: the audio thread allocates nothing. operator new is replaced here, so this is its own program.
#include <cstdio>
#include <cstdlib>
#include <new>

#include "app/engine.h"
#include "check.h"
#include "k2_firmware.h"

namespace {

bool counting = false;  // single-threaded: the tests run one at a time on the main thread
size_t allocations = 0;

void allocStart() {
    allocations = 0;
    counting = true;
}

size_t allocStop() {
    counting = false;
    return allocations;
}

}  // namespace

void* operator new(std::size_t n) {
    if (counting) ++allocations;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n) { return operator new(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
void* operator new(std::size_t n, const std::nothrow_t&) noexcept {
    if (counting) ++allocations;
    return std::malloc(n ? n : 1);
}
void* operator new[](std::size_t n, const std::nothrow_t& t) noexcept { return operator new(n, t); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { std::free(p); }

// The aligned forms (over-aligned types), counted the same way.
namespace {
void* alignedAlloc(std::size_t n, std::align_val_t a) noexcept {
    if (counting) ++allocations;
#ifdef _WIN32
    return _aligned_malloc(n ? n : 1, static_cast<std::size_t>(a));
#else
    const std::size_t al = static_cast<std::size_t>(a);
    return std::aligned_alloc(al, (n + al - 1) / al * al);
#endif
}
void alignedFree(void* p) noexcept {
#ifdef _WIN32
    _aligned_free(p);
#else
    std::free(p);
#endif
}
}  // namespace
void* operator new(std::size_t n, std::align_val_t a) {
    if (void* p = alignedAlloc(n, a)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n, std::align_val_t a) { return operator new(n, a); }
void* operator new(std::size_t n, std::align_val_t a, const std::nothrow_t&) noexcept { return alignedAlloc(n, a); }
void* operator new[](std::size_t n, std::align_val_t a, const std::nothrow_t&) noexcept { return alignedAlloc(n, a); }
void operator delete(void* p, std::align_val_t) noexcept { alignedFree(p); }
void operator delete[](void* p, std::align_val_t) noexcept { alignedFree(p); }
void operator delete(void* p, std::size_t, std::align_val_t) noexcept { alignedFree(p); }
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept { alignedFree(p); }
void operator delete(void* p, std::align_val_t, const std::nothrow_t&) noexcept { alignedFree(p); }
void operator delete[](void* p, std::align_val_t, const std::nothrow_t&) noexcept { alignedFree(p); }


TEST(rt_counter_counts) {
    allocStart();
    int* volatile p = new int(1);
    delete p;
    CHECK_EQ(allocStop(), 1u);
}

TEST(rt_render_does_not_allocate) {
    using k2::app::PanelEvent;
    std::string err;
    auto e = k2::app::Engine::create(loadRoms(K2_ROM_DIR), savedRam(), {}, err);
    if (!e) return std::printf("  skip: %s\n", err.c_str()), void();
    e->prepare(44100);
    std::vector<float> audio(10 * 480);
    float* out[10];
    for (size_t i = 0; i < 10; ++i) out[i] = &audio[i * 480];
    std::vector<uint8_t> sysex(1000, 0x11);
    sysex.front() = 0xF0;
    sysex.back() = 0xF7;
    k2::app::Picture picture;
    int pictures = 0, sent = 0;
    float loudest = 0;
    allocStart();
    for (int i = 0; i < 200; ++i) {
        const uint8_t change[] = {0xC0, uint8_t(i % 90 + 1)}, on[] = {0x90, uint8_t(40 + i % 40), 100}, off[] = {0x80, uint8_t(40 + (i + 35) % 40), 64};
        if (i % 40 == 0) e->midi(change, 2);
        if (i == 50) e->midi(sysex.data(), 1000);
        e->midi(on, 3);
        e->midi(off, 3);
        e->post({PanelEvent::Button, uint8_t(i / 8 % 2 ? Button::Setup : Button::Program), int16_t(i % 8 < 4)});
        e->post({PanelEvent::Key, uint8_t(60 + i / 2 % 12), int16_t(i % 2 ? 0 : 100)});
        for (int c = 0; c < k2::kControls && i % 10 == 0; ++c) e->set(k2::Control(c), i * 37 % 128);
        e->setVolume(float(i % 10) / 10);
        e->render(out, 480);
        for (float x : audio) loudest = std::max(loudest, x);
        e->midiOut([&](int, const uint8_t*, int) { ++sent; });
        pictures += e->picture(picture);
    }
    CHECK_EQ(allocStop(), 0u);
    std::printf("  %d pictures, %d messages, loudest %.3f\n", pictures, sent, double(loudest));
    CHECK(pictures > 10 && sent > 50 && loudest > .01f);
}

int main(int argc, char** argv) { return ens_test::run(argc, argv); }
