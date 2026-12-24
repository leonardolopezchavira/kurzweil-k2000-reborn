// k2emu: runs the K2000 without a window. Options are carried out in the order given.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>

#include "k2/buttons.h"
#include "k2_firmware.h"

namespace {

constexpr uint64_t kMs = 16000;

const char* const kUsage =
    "usage: k2emu [options, carried out in order]\n"
    "  --roms DIR      ROM folder (default roms)\n"
    "  --ram-in FILE   load battery RAM, then power on\n"
    "  --ram-out FILE  save battery RAM\n"
    "  --run MS        run for MS milliseconds of machine time\n"
    "  --press BUTTON  press for 100 ms, then run 200 ms: a name (enter, plus, edit, 1, ...) or a two-digit hex code\n"
    "  --wheel N       turn the wheel by N clicks, then run 200 ms\n"
    "  --key NOTE VEL  key message (hex; velocity 0 = up), then run 200 ms\n"
    "  --screen        print the screen\n"
    "  --log FILE      write every device access from here on to FILE\n"
    "  --where         the ten most-run addresses of the last second\n"
    "  --sent          the bytes the OS sent to the panel processor\n";

int fail(const std::string& why) {
    std::fprintf(stderr, "k2emu: %s\n", why.c_str());
    return 1;
}

}  // namespace

int main(int argc, char** argv) {
    std::string romDir = "roms";
    std::unique_ptr<k2::Machine> m;
    std::map<uint32_t, int> pcs;
    std::FILE* log = nullptr;

    const auto run = [&](uint64_t ms) {
        const uint64_t last = std::min<uint64_t>(ms, 1000);
        m->run((ms - last) * kMs);
        pcs.clear();
        m->cpu.onInstruction = [&](uint32_t pc) { ++pcs[pc]; };
        m->run(last * kMs);
        m->cpu.onInstruction = nullptr;
    };

    for (int i = 1; i < argc; ++i) {
        const std::string opt = argv[i];
        const bool takes = opt == "--roms" || opt == "--ram-in" || opt == "--ram-out" || opt == "--run" ||
                           opt == "--press" || opt == "--wheel" || opt == "--key" || opt == "--log";
        if (i + (opt == "--key" ? 2 : takes ? 1 : 0) >= argc) {
            std::fputs(kUsage, stderr);
            return 2;
        }
        if (opt == "--roms") {
            romDir = argv[++i];
            continue;
        }
        if (!m) {
            std::string err;
            m = k2::Machine::create(loadRoms(romDir), err);
            if (!m) return fail(romDir + "/" + err);
            m->powerOn();
        }
        if (opt == "--ram-in") {
            const std::string path = argv[++i];
            const auto ram = readFile(path);
            if (!m->setRam(ram))
                return fail(path + ": " + std::to_string(ram.size()) + " bytes, expected " + std::to_string(m->ram().size()));
            m->powerOn();
        } else if (opt == "--ram-out") {
            std::ofstream f(argv[++i], std::ios::binary);
            f.write(reinterpret_cast<const char*>(m->ram().data()), std::streamsize(m->ram().size()));
            if (!f.flush()) return fail(std::string("cannot write ") + argv[i]);
        } else if (opt == "--run") {
            run(std::strtoull(argv[++i], nullptr, 10));
        } else if (opt == "--press") {
            const std::string name = argv[++i];
            char* end = nullptr;
            unsigned long value = name.size() > 1 ? std::strtoul(name.c_str(), &end, 16) : 256;  // two digits: a code
            if (end && *end) value = 256;
            for (const auto& b : k2::kButtons)
                if (name == b.name) value = unsigned(b.code);
            if (value > 0x7F) return fail("unknown button " + name);
            const auto code = uint8_t(value);
            m->scanner.button(code, true);
            run(100);
            m->scanner.button(code, false);
            run(200);
        } else if (opt == "--wheel") {
            m->scanner.wheel(std::atoi(argv[++i]));
            run(200);
        } else if (opt == "--key") {
            const auto note = uint8_t(std::strtoul(argv[++i], nullptr, 16));
            m->scanner.key(note, uint8_t(std::strtoul(argv[++i], nullptr, 16)));
            run(200);
        } else if (opt == "--screen") {
            std::printf("%s", m->screen().c_str());
        } else if (opt == "--log") {
            log = std::fopen(argv[++i], "w");
            if (!log) return fail(std::string("cannot write ") + argv[i]);
            m->onDevice = [&log](const k2::BusEvent& e) {
                std::fprintf(log, "%.3f %06x %c%d %06x %0*x\n", double(e.cycle) / double(kMs), unsigned(e.pc),
                             e.write ? 'W' : 'R', e.size, unsigned(e.addr), e.size * 2, unsigned(e.value));
            };
        } else if (opt == "--where") {
            std::vector<std::pair<int, uint32_t>> top;
            for (const auto& p : pcs) top.push_back({p.second, p.first});
            std::sort(top.rbegin(), top.rend());
            for (size_t k = 0; k < top.size() && k < 10; ++k) std::printf("%06x %d\n", unsigned(top[k].second), top[k].first);
        } else if (opt == "--sent") {
            for (uint8_t b : m->scanner.heard()) std::printf("%02X ", b);
            std::printf("\n");
        } else {
            std::fputs(kUsage, stderr);
            return 2;
        }
    }
    if (log) std::fclose(log);
    if (argc < 2) std::fputs(kUsage, stderr);
    return argc < 2 ? 2 : 0;
}
