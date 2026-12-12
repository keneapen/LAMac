#include <cmath>
#include <cstdint>

#include "kernel/guest_memory.h"
#include "test_util.h"

using lanoire::kernel::GuestMemory;
using lanoire::kernel::GuestPtr;
using lanoire::kernel::PageProtection;
using lanoire::kernel::kGuestPageSize;

static void test_big_endian_round_trips_and_unaligned() {
    GuestMemory mem;
    CHECK(mem.reserve());
    CHECK((reinterpret_cast<uintptr_t>(mem.host_base()) & 31u) == 0u);
    CHECK(mem.commit(0x10000u, 0x4000u, PageProtection::ReadWrite));

    // Aligned and unaligned addresses within the same committed region.
    constexpr uint64_t base = 0x10003u;

    mem.store_u8(base + 0u, 0xA5u);
    CHECK(mem.load_u8(base + 0u) == 0xA5u);

    mem.store_u16(base + 1u, 0x1234u);
    CHECK(mem.load_u16(base + 1u) == 0x1234u);
    CHECK(mem.translate(base + 1u)[0] == 0x12u);
    CHECK(mem.translate(base + 1u)[1] == 0x34u);

    mem.store_u32(base + 3u, 0x89ABCDEFu);
    CHECK(mem.load_u32(base + 3u) == 0x89ABCDEFu);
    CHECK(mem.translate(base + 3u)[0] == 0x89u);
    CHECK(mem.translate(base + 3u)[3] == 0xEFu);

    mem.store_u64(base + 7u, 0x0102030405060708ull);
    CHECK(mem.load_u64(base + 7u) == 0x0102030405060708ull);

    mem.store_f32(base + 15u, -12.5f);
    CHECK(std::fabs(mem.load_f32(base + 15u) - (-12.5f)) < 1e-6f);

    mem.store_f64(base + 19u, 3.141592653589793);
    CHECK(std::fabs(mem.load_f64(base + 19u) - 3.141592653589793) < 1e-12);
}

static void test_4kb_guest_vs_16kb_host_page_boundaries_and_sigbus_regression() {
    GuestMemory mem;
    CHECK(mem.reserve());

    // Reject PageProtection::None in commit().
    CHECK(!mem.commit(0x1000u, kGuestPageSize, PageProtection::None));

    // Commit 0x1000 RW and 0x2000 Read inside the first 16 KB host page (0x0000..0x4000).
    CHECK(mem.commit(0x1000u, kGuestPageSize, PageProtection::ReadWrite));
    CHECK(mem.commit(0x2000u, kGuestPageSize, PageProtection::Read));

    const auto p0 = mem.page_state(0x0000u);
    const auto p1 = mem.page_state(0x1000u);
    const auto p2 = mem.page_state(0x2000u);

    CHECK(p0.reserved && !p0.committed && p0.protection == PageProtection::None);
    CHECK(p1.reserved && p1.committed && p1.protection == PageProtection::ReadWrite);
    CHECK(p2.reserved && p2.committed && p2.protection == PageProtection::Read);

    // Write pattern to 0x1000, decommit 0x1000 while 0x2000 stays Read, then recommit and write.
    mem.store_u32(0x1000u, 0x11223344u);
    CHECK(mem.load_u32(0x1000u) == 0x11223344u);
    CHECK(mem.decommit(0x1000u, kGuestPageSize));
    CHECK(!mem.page_state(0x1000u).committed);
    CHECK(mem.page_state(0x2000u).committed);
    CHECK(mem.page_state(0x2000u).protection == PageProtection::Read);

    CHECK(mem.commit(0x1000u, kGuestPageSize, PageProtection::ReadWrite));
    CHECK(mem.load_u32(0x1000u) == 0u);
    mem.store_u32(0x1000u, 0xAABBCCDDu);
    CHECK(mem.load_u32(0x1000u) == 0xAABBCCDDu);

    CHECK(mem.decommit(0x1000u, kGuestPageSize));
    CHECK(mem.decommit(0x2000u, kGuestPageSize));
    CHECK(!mem.page_state(0x1000u).committed);
    CHECK(!mem.page_state(0x2000u).committed);
}

static void test_unaligned_decommit_zeroes_whole_4kb_page() {
    GuestMemory mem;
    CHECK(mem.reserve());
    CHECK(mem.commit(0x1000u, kGuestPageSize, PageProtection::ReadWrite));

    mem.store_u32(0x1000u, 0xDEADBEEFu);
    mem.store_u32(0x1900u, 0xCAFEBABEu);

    CHECK(mem.decommit(0x1800u, 0x100u));
    CHECK(!mem.page_state(0x1000u).committed);

    CHECK(mem.commit(0x1000u, kGuestPageSize, PageProtection::ReadWrite));
    for (uint64_t offset = 0u; offset < kGuestPageSize; ++offset) {
        CHECK(mem.load_u8(0x1000u + offset) == 0u);
    }
}

static void test_unaligned_commit_crossing_16kb_boundary() {
    GuestMemory mem;
    CHECK(mem.reserve());

    // Start 0x1800 bytes into host page 0x0000..0x4000 and span 0x3000 bytes
    // (0x1800..0x4800), crossing the 0x4000 16 KB host-page boundary.
    constexpr uint64_t start = 0x1800u;
    constexpr uint64_t len   = 0x3000u;
    CHECK(mem.commit(start, len, PageProtection::ReadWrite));

    CHECK(!mem.page_state(0x0000u).committed);
    CHECK(mem.page_state(0x1000u).committed);
    CHECK(mem.page_state(0x3000u).committed);
    CHECK(mem.page_state(0x4000u).committed);
    CHECK(!mem.page_state(0x5000u).committed);

    mem.store_u32(start, 0x0BADF00Du);
    mem.store_u32(0x4000u, 0xCAFE1234u);
    CHECK(mem.load_u32(start) == 0x0BADF00Du);
    CHECK(mem.load_u32(0x4000u) == 0xCAFE1234u);

    CHECK(mem.decommit(start, len));
    CHECK(!mem.page_state(0x1000u).committed);
    CHECK(!mem.page_state(0x4000u).committed);
}

static void test_oob_try_translate_and_guest_ptr_semantics() {
    GuestMemory mem;
    CHECK(mem.reserve());

    CHECK(mem.try_translate_range(0x100000000ull, 1u) == nullptr);
    CHECK(mem.try_translate_range(0xFFFFFFFFull, 4u) == nullptr);
    CHECK(mem.try_translate_range(0x1000u, 0x100000000ull) == nullptr);

    // GuestPtr null semantics: addr == 0 is falsy even with a non-null GuestMemory*.
    GuestPtr<uint32_t> null_ptr(&mem, 0u);
    CHECK(!static_cast<bool>(null_ptr));
    GuestPtr<uint32_t> default_ptr;
    CHECK(!static_cast<bool>(default_ptr));

    CHECK(mem.commit(0x20000u, 0x4000u, PageProtection::ReadWrite));
    GuestPtr<uint32_t> p(&mem, 0x20000u);
    CHECK(static_cast<bool>(p));
    GuestPtr<uint32_t> p2 = p + 3;
    CHECK(p2.addr() == 0x20000u + 3u * sizeof(uint32_t));
    CHECK((p2 - p) == 3);
    CHECK(p < p2);
    CHECK(p2 > p);

    ++p2;
    CHECK((p2 - p) == 4);
    --p2;
    CHECK((p2 - p) == 3);
    p2 -= 2;
    CHECK((p2 - p) == 1);

    p.store(0xCAFEBABEu);
    (p + 1).store(0xDEADBEEFu);
    CHECK(p.load() == 0xCAFEBABEu);
    CHECK((p + 1).load() == 0xDEADBEEFu);
}

int main() {
    test_big_endian_round_trips_and_unaligned();
    test_4kb_guest_vs_16kb_host_page_boundaries_and_sigbus_regression();
    test_unaligned_decommit_zeroes_whole_4kb_page();
    test_unaligned_commit_crossing_16kb_boundary();
    test_oob_try_translate_and_guest_ptr_semantics();
    return TEST_EXIT_CODE();
}
