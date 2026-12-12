#include "recomp/stub_recomp.h"

namespace lanoire::recomp {

StubExecutionResult run_stub_entry(uint32_t guest_tick_hz, uint32_t present_hz) {
    // TODO(M3): Wire generated PPC functions and host guest-memory context here.
    StubExecutionResult result{};
    result.executed_stub = true;
    result.entry_address = kUnsetGuestAddress;
    result.guest_tick_hz = guest_tick_hz;
    result.present_hz = present_hz;
    return result;
}

} // namespace lanoire::recomp
