#include <cmath>
#include <cstdint>

#include "kernel/fiber.h"
#include "kernel/func_table.h"
#include "kernel/timebase.h"
#include "test_util.h"

using lanoire::kernel::Fiber;
using lanoire::kernel::FunctionLookupTable;
using lanoire::kernel::FunctionTableConfig;
using lanoire::kernel::GuestMemory;
using lanoire::kernel::TimebaseClock;
using lanoire::kernel::kGuestTimebaseFreqHz;

namespace {

struct FiberPingPongState {
    Fiber* host_fiber{nullptr};
    Fiber* worker_fiber{nullptr};
    int iterations{0};
    double simd_accum{0.0};
};

void worker_fiber_entry(void* raw_arg) {
    auto* st = static_cast<FiberPingPongState*>(raw_arg);
    volatile double d8_val = 123.5;
    volatile double d15_val = -456.25;

    for (int i = 0; i < 4; ++i) {
        st->iterations += 1;
        d8_val += 1.5;
        d15_val -= 2.25;
        Fiber::switch_to(*st->worker_fiber, *st->host_fiber);
    }

    st->simd_accum = d8_val + d15_val;
    Fiber::switch_to(*st->worker_fiber, *st->host_fiber);
}

int sample_target_fn() {
    return 4242;
}

} // namespace

static void test_timebase_conversions_and_monotonicity() {
    CHECK(kGuestTimebaseFreqHz == 49875000ull);
    CHECK(TimebaseClock::ns_to_ticks(1000000000ull) == 49875000ull);
    CHECK(TimebaseClock::ticks_to_ns(49875000ull) == 1000000000ull);
    CHECK(TimebaseClock::ticks_for_hz(30u) == 49875000ull / 30u);

    TimebaseClock clock;
    const uint64_t t0 = clock.now_ticks();
    volatile uint64_t sink = 0u;
    for (uint64_t i = 0u; i < 50000u; ++i) {
        sink += i;
    }
    (void)sink;
    const uint64_t t1 = clock.now_ticks();
    CHECK(t1 >= t0);
    CHECK(clock.elapsed_ticks() <= t1 - t0 + 1000000ull);
}

static void test_arm64_fiber_context_switch_and_fp_preserve() {
    Fiber host_fiber;
    FiberPingPongState state{};
    Fiber worker_fiber(&worker_fiber_entry, &state);
    CHECK(worker_fiber.valid());

    state.host_fiber = &host_fiber;
    state.worker_fiber = &worker_fiber;

    for (int step = 0; step < 5; ++step) {
        Fiber::switch_to(host_fiber, worker_fiber);
    }

    CHECK(state.iterations == 4);
    CHECK(std::fabs(state.simd_accum - ((123.5 + 4.0 * 1.5) + (-456.25 - 4.0 * 2.25))) < 1e-9);
}

static void test_function_lookup_table_in_4gb_reservation() {
    GuestMemory mem;
    CHECK(mem.reserve());

    FunctionTableConfig cfg{};
    cfg.image_base = 0x100000u;
    cfg.image_size = 0x20000u;
    cfg.code_base  = 0x101000u;
    cfg.code_size  = 0x10000u;

    FunctionLookupTable lut;
    CHECK(lut.init(mem, cfg));
    CHECK(lut.is_initialized());
    CHECK(lut.table_guest_offset() == 0x120000u);
    CHECK(lut.table_size_bytes() == 0x20000u);

    const auto fn_addr = reinterpret_cast<uintptr_t>(&sample_target_fn);
    CHECK(lut.set_function(0x101000u, fn_addr));
    CHECK(lut.get_function(0x101000u) == fn_addr);
    CHECK(lut.get_function(0x100FFCu) == 0u);
    CHECK(lut.get_function(0x111000u) == 0u);

    // Verify expected slot offset formula: base + image_base + image_size + (addr - code_base) * 2
    const uint8_t* expected_slot =
        mem.host_base() + cfg.image_base + cfg.image_size + (0x101000u - cfg.code_base) * 2u;
    uintptr_t read_back = 0u;
    for (std::size_t i = 0u; i < sizeof(uintptr_t); ++i) {
        reinterpret_cast<uint8_t*>(&read_back)[i] = expected_slot[i];
    }
    CHECK(read_back == fn_addr);

    lut.reset();
    CHECK(!lut.is_initialized());
}

int main() {
    test_timebase_conversions_and_monotonicity();
    test_arm64_fiber_context_switch_and_fp_preserve();
    test_function_lookup_table_in_4gb_reservation();
    return TEST_EXIT_CODE();
}
