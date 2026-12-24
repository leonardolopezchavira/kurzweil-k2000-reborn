#include <cstdio>
#include <cstring>

#include "check.h"

// Usage: k2_tests [text | -text]...  runs the tests whose name contains one of the texts and none of the -texts.
static bool wanted(const char* name, int argc, char** argv) {
    bool any = false, hit = false;
    for (int i = 1; i < argc; ++i) {
        if (argv[i][0] == '-') {
            if (std::strstr(name, argv[i] + 1)) return false;
        } else {
            any = true;
            hit = hit || std::strstr(name, argv[i]);
        }
    }
    return hit || !any;
}

int main(int argc, char** argv) {
    int passed = 0, failed = 0;
    for (const auto& c : ens_test::registry()) {
        if (!wanted(c.name, argc, argv)) continue;
        ens_test::failures() = 0;
        std::printf("[ RUN  ] %s\n", c.name);
        c.fn();
        if (ens_test::failures() == 0) {
            ++passed;
            std::printf("[  OK  ] %s\n", c.name);
        } else {
            ++failed;
            std::printf("[ FAIL ] %s\n", c.name);
        }
    }
    std::printf("%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
