#pragma once

#include <cstdint>

namespace lanoire::recomp {

// TODO(M2/M3): Replace stub symbols once XenonAnalyse / XenonRecomp generates
// real recompiled translation units from a user-supplied L.A. Noire XEX.
constexpr uint32_t kUnsetGuestAddress = 0u;

struct StubExecutionResult {
    bool executed_stub{false};
    uint32_t entry_address{kUnsetGuestAddress};
    uint32_t guest_tick_hz{30u};
    uint32_t present_hz{60u};
};

StubExecutionResult run_stub_entry(uint32_t guest_tick_hz = 30u, uint32_t present_hz = 60u);

} // namespace lanoire::recomp
