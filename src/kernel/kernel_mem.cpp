#include "kernel/kernel_mem.h"

namespace lanoire::kernel {

uint32_t GuestVirtualAllocator::align_up_u32(uint32_t value, uint32_t align) noexcept {
    if (align == 0u) {
        return value;
    }
    const uint64_t widened = static_cast<uint64_t>(value) + static_cast<uint64_t>(align) - 1u;
    const uint64_t mask = ~(static_cast<uint64_t>(align) - 1u);
    return static_cast<uint32_t>(widened & mask);
}

bool GuestVirtualAllocator::init(GuestMemory* mem, uint32_t arena_base, uint32_t arena_size) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (mem == nullptr || !mem->is_reserved() || arena_size == 0u) {
        return false;
    }
    const uint64_t base64 = static_cast<uint64_t>(arena_base);
    const uint64_t size64 = static_cast<uint64_t>(arena_size);
    if (base64 >= kGuestAddressSpaceSize || size64 > kGuestAddressSpaceSize - base64) {
        return false;
    }

    mem_ = mem;
    arena_base_ = arena_base;
    arena_size_ = arena_size;
    cursor_ = arena_base;
    allocated_bytes_ = 0u;
    return true;
}

void GuestVirtualAllocator::reset() noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    mem_ = nullptr;
    arena_base_ = 0u;
    arena_size_ = 0u;
    cursor_ = 0u;
    allocated_bytes_ = 0u;
}

uint32_t GuestVirtualAllocator::allocate_virtual_memory(uint32_t size,
                                                        PageProtection prot,
                                                        uint32_t align) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (mem_ == nullptr || !mem_->is_reserved() || size == 0u || prot == PageProtection::None) {
        return 0u;
    }

    const uint32_t effective_align = (align < kGuestPageSize)
                                         ? static_cast<uint32_t>(kGuestPageSize)
                                         : align_up_u32(align, static_cast<uint32_t>(kGuestPageSize));
    const uint32_t aligned_size = align_up_u32(size, static_cast<uint32_t>(kGuestPageSize));
    if (aligned_size == 0u) {
        return 0u;
    }

    const uint64_t start64 = align_up_u32(cursor_, effective_align);
    const uint64_t arena_end64 = static_cast<uint64_t>(arena_base_) + static_cast<uint64_t>(arena_size_);
    if (start64 >= arena_end64 || static_cast<uint64_t>(aligned_size) > arena_end64 - start64) {
        return 0u;
    }

    const uint32_t addr = static_cast<uint32_t>(start64);
    if (!mem_->commit(addr, aligned_size, prot)) {
        return 0u;
    }

    cursor_ = static_cast<uint32_t>(start64 + static_cast<uint64_t>(aligned_size));
    allocated_bytes_ += aligned_size;
    return addr;
}

bool GuestVirtualAllocator::free_virtual_memory(uint32_t guest_addr, uint32_t size) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (mem_ == nullptr || !mem_->is_reserved() || size == 0u) {
        return false;
    }

    const uint64_t addr64 = static_cast<uint64_t>(guest_addr);
    const uint64_t size64 = static_cast<uint64_t>(size);
    const uint64_t arena_base64 = static_cast<uint64_t>(arena_base_);
    const uint64_t arena_end64 = arena_base64 + static_cast<uint64_t>(arena_size_);

    if (addr64 < arena_base64 || addr64 >= arena_end64 || size64 > arena_end64 - addr64) {
        return false;
    }

    if (!mem_->decommit(guest_addr, size)) {
        return false;
    }

    const uint32_t aligned_size = align_up_u32(size, static_cast<uint32_t>(kGuestPageSize));
    if (allocated_bytes_ >= aligned_size) {
        allocated_bytes_ -= aligned_size;
    } else {
        allocated_bytes_ = 0u;
    }
    return true;
}

GuestMemoryBasicInfo GuestVirtualAllocator::query_virtual_memory(uint32_t guest_addr) const {
    std::lock_guard<std::mutex> lock(mutex_);
    GuestMemoryBasicInfo info{};
    info.base_address = guest_addr;
    info.allocation_base = guest_addr;
    info.region_size = static_cast<uint32_t>(kGuestPageSize);

    if (mem_ == nullptr || !mem_->is_reserved()) {
        return info;
    }

    const GuestPageState st = mem_->page_state(guest_addr);
    info.committed = st.committed;
    info.protection = st.protection;
    return info;
}

uint32_t GuestVirtualAllocator::bytes_allocated() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return allocated_bytes_;
}

} // namespace lanoire::kernel
