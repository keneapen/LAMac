#include <cstdint>
#include <filesystem>

#include "kernel/kernel_mem.h"
#include "kernel/kernel_sync.h"
#include "kernel/vfs.h"
#include "test_util.h"

using lanoire::kernel::EventType;
using lanoire::kernel::GuestMemory;
using lanoire::kernel::GuestVirtualAllocator;
using lanoire::kernel::KernelCriticalSection;
using lanoire::kernel::KernelEvent;
using lanoire::kernel::KernelSemaphore;
using lanoire::kernel::PageProtection;
using lanoire::kernel::VirtualFileSystem;
using lanoire::kernel::kWaitSuccess;
using lanoire::kernel::kWaitTimeout;

static void test_kernel_event_and_semaphore_and_cs() {
    KernelEvent auto_ev(EventType::Synchronization, false);
    CHECK(!auto_ev.is_signaled());
    CHECK(auto_ev.wait(1u) == kWaitTimeout);
    auto_ev.set();
    CHECK(auto_ev.is_signaled());
    CHECK(auto_ev.wait(1u) == kWaitSuccess);
    CHECK(!auto_ev.is_signaled());

    KernelEvent manual_ev(EventType::Notification, false);
    manual_ev.set();
    CHECK(manual_ev.wait(1u) == kWaitSuccess);
    CHECK(manual_ev.wait(1u) == kWaitSuccess);
    manual_ev.reset();
    CHECK(!manual_ev.is_signaled());

    KernelSemaphore sem(1, 3);
    CHECK(sem.count() == 1);
    CHECK(sem.wait(1u) == kWaitSuccess);
    CHECK(sem.count() == 0);
    CHECK(sem.wait(1u) == kWaitTimeout);
    CHECK(sem.release(2) == 0);
    CHECK(sem.count() == 2);

    KernelCriticalSection cs;
    cs.enter();
    CHECK(cs.try_enter());
    cs.leave();
    cs.leave();
}

static void test_guest_virtual_allocator_shim() {
    GuestMemory mem;
    CHECK(mem.reserve());

    GuestVirtualAllocator alloc;
    CHECK(alloc.init(&mem, 0x10000000u, 0x100000u));
    CHECK(alloc.is_initialized());

    const uint32_t p1 = alloc.allocate_virtual_memory(0x1200u, PageProtection::ReadWrite);
    CHECK(p1 == 0x10000000u);
    CHECK(alloc.bytes_allocated() == 0x2000u);

    const auto info = alloc.query_virtual_memory(p1);
    CHECK(info.committed);
    CHECK(info.protection == PageProtection::ReadWrite);

    mem.store_u32(p1, 0x13572468u);
    CHECK(mem.load_u32(p1) == 0x13572468u);

    CHECK(alloc.free_virtual_memory(p1, 0x2000u));
    CHECK(alloc.bytes_allocated() == 0u);
    CHECK(!alloc.query_virtual_memory(p1).committed);
}

static void test_vfs_mount_and_path_resolution() {
    VirtualFileSystem vfs;
    CHECK(vfs.mount("game:\\", "/tmp/lanoire_disc1"));
    CHECK(vfs.mount("disc2:/", "/tmp/lanoire_disc2"));
    CHECK(vfs.is_mounted("GAME"));
    CHECK(vfs.is_mounted("disc2"));
    CHECK(vfs.mount_count() == 2u);

    std::filesystem::path resolved;
    CHECK(vfs.resolve_path("game:\\data\\case01.str", resolved));
    CHECK(resolved == std::filesystem::path("/tmp/lanoire_disc1/data/case01.str"));

    CHECK(vfs.resolve_path("disc2:/movies/intro.bik", resolved));
    CHECK(resolved == std::filesystem::path("/tmp/lanoire_disc2/movies/intro.bik"));

    // Reject path traversal outside mounted root.
    CHECK(!vfs.resolve_path("game:\\..\\secret.bin", resolved));
    CHECK(!vfs.resolve_path("unmounted:\\foo.bin", resolved));

    CHECK(vfs.unmount("disc2"));
    CHECK(!vfs.is_mounted("disc2"));
}

int main() {
    test_kernel_event_and_semaphore_and_cs();
    test_guest_virtual_allocator_shim();
    test_vfs_mount_and_path_resolution();
    return TEST_EXIT_CODE();
}
