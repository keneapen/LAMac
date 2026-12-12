#include "recomp/stub_recomp.h"
#include "test_util.h"

int main() {
    const auto res = lanoire::recomp::run_stub_entry();
    CHECK(res.executed_stub);
    CHECK(res.entry_address == lanoire::recomp::kUnsetGuestAddress);
    CHECK(res.guest_tick_hz == 30u);
    CHECK(res.present_hz == 60u);
    return TEST_EXIT_CODE();
}
