#include <cassert>

#include "recomp/stub_recomp.h"

int main() {
    const auto res = lanoire::recomp::run_stub_entry();
    (void)res;
    assert(res.executed_stub);
    assert(res.entry_address == lanoire::recomp::kUnsetGuestAddress);
    assert(res.guest_tick_hz == 30u);
    assert(res.present_hz == 60u);
    return 0;
}
