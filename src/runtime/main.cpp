#include <iostream>

#include "recomp/stub_recomp.h"

int main() {
    // TODO(M1+): Replace stub runner with guest memory map, kernel shims,
    // scheduler/fiber runner, and Metal renderer once earlier milestones land.
    const auto stub = lanoire::recomp::run_stub_entry(30u, 60u);
    std::cout << "LANoire Phase 1 stub initialized"
              << " (executed_stub=" << stub.executed_stub
              << ", guest_tick_hz=" << stub.guest_tick_hz
              << ", present_hz=" << stub.present_hz << ")\n";
    return stub.executed_stub ? 0 : 1;
}
