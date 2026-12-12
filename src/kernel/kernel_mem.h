#pragma once

#include <cstdint>
#include <mutex>

#include "kernel/guest_memory.h"

namespace lanoire::kernel {

inline constexpr uint32_t kDefaultGuestHeapBase = 0x10000000u; // 256 MB guest virtual base
inline constexpr uint32_t kDefaultGuestHeapSize = 0x10000000u; // 256 MB bump/free arena

struct GuestMemoryBasicInfo {
    uint32_t base_address{0u};
    uint32_t allocation_base{0u};
    uint32_t region_size{0u};
    bool committed{false};
    PageProtection protection{PageProtection::None};
};

// Lightweight Xbox 360 NtAllocateVirtualMemory / NtFreeVirtualMemory /
// NtQueryVirtualMemory shim layered over GuestMemory.
class GuestVirtualAllocator {
public:
    GuestVirtualAllocator() = default;

    bool init(GuestMemory* mem,
              uint32_t arena_base = kDefaultGuestHeapBase,
              uint32_t arena_size = kDefaultGuestHeapSize);
    void reset() noexcept;

    bool is_initialized() const noexcept { return mem_ != nullptr && arena_size_ != 0u; }

    // Allocates and commits aligned guest pages inside the managed arena.
    // Returns 0 on failure.
    uint32_t allocate_virtual_memory(uint32_t size,
                                     PageProtection prot = PageProtection::ReadWrite,
                                     uint32_t align = kGuestPageSize);

    // Decommits a previously allocated guest region.
    bool free_virtual_memory(uint32_t guest_addr, uint32_t size);

    GuestMemoryBasicInfo query_virtual_memory(uint32_t guest_addr) const;

    uint32_t arena_base() const noexcept { return arena_base_; }
    uint32_t arena_size() const noexcept { return arena_size_; }
    uint32_t bytes_allocated() const;

private:
    static uint32_t align_up_u32(uint32_t value, uint32_t align) noexcept;

    GuestMemory* mem_{nullptr};
    uint32_t arena_base_{0u};
    uint32_t arena_size_{0u};
    uint32_t cursor_{0u};
    uint32_t allocated_bytes_{0u};
    mutable std::mutex mutex_;
};

} // namespace lanoire::kernel
