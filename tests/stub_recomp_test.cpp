#include <cstdio>

#include "recomp/stub_recomp.h"

// Not assert(): Release defines NDEBUG, which would compile the checks out.
static int g_failures = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::fprintf(stderr, "CHECK failed: %s (%s:%d)\n", #cond,        \
                         __FILE__, __LINE__);                                \
            ++g_failures;                                                    \
        }                                                                    \
    } while (0)

int main() {
    const auto res = lanoire::recomp::run_stub_entry();
    CHECK(res.executed_stub);
    CHECK(res.entry_address == lanoire::recomp::kUnsetGuestAddress);
    CHECK(res.guest_tick_hz == 30u);
    CHECK(res.present_hz == 60u);
    return g_failures == 0 ? 0 : 1;
}
