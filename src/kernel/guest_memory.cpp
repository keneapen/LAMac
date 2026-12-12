#include "kernel/guest_memory.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/mman.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace lanoire::kernel {

namespace {

[[noreturn]] void abort_oob_access(const char* op, uint64_t guest_addr, uint64_t size) {
    std::fprintf(stderr,
                 "GuestMemory out-of-range %s: guest_addr=0x%llx size=0x%llx (limit=0x%llx)\n",
                 op,
                 static_cast<unsigned long long>(guest_addr),
                 static_cast<unsigned long long>(size),
                 static_cast<unsigned long long>(kGuestAddressSpaceSize));
    std::abort();
}

} // namespace

GuestMemory::GuestMemory() {
    const long page_sz = ::sysconf(_SC_PAGESIZE);
    if (page_sz > 0) {
        host_page_size_ = static_cast<uint64_t>(page_sz);
    }
}

GuestMemory::~GuestMemory() {
    release();
}

GuestMemory::GuestMemory(GuestMemory&& other) noexcept
    : base_(other.base_),
      host_page_size_(other.host_page_size_),
      pages_(std::move(other.pages_)) {
    other.base_ = nullptr;
}

GuestMemory& GuestMemory::operator=(GuestMemory&& other) noexcept {
    if (this != &other) {
        release();
        base_ = other.base_;
        host_page_size_ = other.host_page_size_;
        pages_ = std::move(other.pages_);
        other.base_ = nullptr;
    }
    return *this;
}

uint64_t GuestMemory::align_down(uint64_t value, uint64_t align) noexcept {
    return value & ~(align - 1u);
}

uint64_t GuestMemory::align_up(uint64_t value, uint64_t align) noexcept {
    return (value + align - 1u) & ~(align - 1u);
}

int GuestMemory::protection_rank(PageProtection prot) noexcept {
    switch (prot) {
        case PageProtection::None:
            return 0;
        case PageProtection::Read:
        case PageProtection::ReadExecute: // Guest execute only; host never maps PROT_EXEC.
            return 1;
        case PageProtection::ReadWrite:
            return 2;
    }
    return 0;
}

PageProtection GuestMemory::max_protection(PageProtection a, PageProtection b) noexcept {
    return (protection_rank(a) >= protection_rank(b)) ? a : b;
}

int GuestMemory::to_posix_prot(PageProtection prot) noexcept {
    // Recompiled code runs natively on arm64; guest memory is never executed on
    // the host, and PROT_EXEC on anonymous memory is a macOS arm64 hazard.
    switch (prot) {
        case PageProtection::None:
            return PROT_NONE;
        case PageProtection::Read:
        case PageProtection::ReadExecute:
            return PROT_READ;
        case PageProtection::ReadWrite:
            return PROT_READ | PROT_WRITE;
    }
    return PROT_NONE;
}

bool GuestMemory::reserve() {
    if (base_ != nullptr) {
        return true;
    }

    void* ptr = ::mmap(
        nullptr,
        static_cast<size_t>(kGuestAddressSpaceSize),
        PROT_NONE,
        MAP_PRIVATE | MAP_ANON | MAP_NORESERVE,
        -1,
        0);
    if (ptr == MAP_FAILED) {
        return false;
    }

    base_ = static_cast<uint8_t*>(ptr);
    pages_.assign(static_cast<size_t>(kGuestPageCount),
                  GuestPageState{true, false, PageProtection::None});
    return true;
}

void GuestMemory::release() {
    if (base_ != nullptr) {
        ::munmap(base_, static_cast<size_t>(kGuestAddressSpaceSize));
        base_ = nullptr;
    }
    pages_.clear();
}

bool GuestMemory::commit(uint64_t guest_addr, uint64_t size, PageProtection prot) {
    if (base_ == nullptr || size == 0u || prot == PageProtection::None) {
        return false;
    }
    if (guest_addr >= kGuestAddressSpaceSize || size > kGuestAddressSpaceSize - guest_addr) {
        return false;
    }

    const uint64_t aligned_start = align_down(guest_addr, kGuestPageSize);
    const uint64_t aligned_end   = align_up(guest_addr + size, kGuestPageSize);
    const uint64_t first_guest_page = aligned_start / kGuestPageSize;
    const uint64_t last_guest_page  = (aligned_end - 1u) / kGuestPageSize;

    // Save only the affected 4 KB guest page slice so rollback never copies the
    // entire 1M-page table.
    const std::vector<GuestPageState> affected_backup(
        pages_.begin() + static_cast<std::ptrdiff_t>(first_guest_page),
        pages_.begin() + static_cast<std::ptrdiff_t>(last_guest_page + 1u));

    auto rollback_affected = [&]() {
        std::copy(affected_backup.begin(), affected_backup.end(),
                  pages_.begin() + static_cast<std::ptrdiff_t>(first_guest_page));
    };

    for (uint64_t idx = first_guest_page; idx <= last_guest_page; ++idx) {
        pages_[static_cast<size_t>(idx)].reserved   = true;
        pages_[static_cast<size_t>(idx)].committed  = true;
        pages_[static_cast<size_t>(idx)].protection = prot;
    }

    const uint64_t host_start = align_down(aligned_start, host_page_size_);
    const uint64_t host_end   = align_up(aligned_end, host_page_size_);

    for (uint64_t hp = host_start; hp < host_end; hp += host_page_size_) {
        const uint64_t sub_first = hp / kGuestPageSize;
        const uint64_t sub_last  = (hp + host_page_size_ - 1u) / kGuestPageSize;

        PageProtection combined = PageProtection::None;
        for (uint64_t s = sub_first; s <= sub_last && s < kGuestPageCount; ++s) {
            if (pages_[static_cast<size_t>(s)].committed) {
                combined = max_protection(combined, pages_[static_cast<size_t>(s)].protection);
            }
        }

        if (::mprotect(base_ + hp, static_cast<size_t>(host_page_size_), to_posix_prot(combined)) != 0) {
            rollback_affected();
            return false;
        }
    }

    return true;
}

bool GuestMemory::decommit(uint64_t guest_addr, uint64_t size) {
    if (base_ == nullptr || size == 0u) {
        return false;
    }
    if (guest_addr >= kGuestAddressSpaceSize || size > kGuestAddressSpaceSize - guest_addr) {
        return false;
    }

    const uint64_t aligned_start = align_down(guest_addr, kGuestPageSize);
    const uint64_t aligned_end   = align_up(guest_addr + size, kGuestPageSize);
    const uint64_t first_guest_page = aligned_start / kGuestPageSize;
    const uint64_t last_guest_page  = (aligned_end - 1u) / kGuestPageSize;

    // Save only the affected 4 KB guest page slice so rollback never copies the
    // entire 1M-page table.
    const std::vector<GuestPageState> affected_backup(
        pages_.begin() + static_cast<std::ptrdiff_t>(first_guest_page),
        pages_.begin() + static_cast<std::ptrdiff_t>(last_guest_page + 1u));

    auto rollback_affected = [&]() {
        std::copy(affected_backup.begin(), affected_backup.end(),
                  pages_.begin() + static_cast<std::ptrdiff_t>(first_guest_page));
    };

    for (uint64_t idx = first_guest_page; idx <= last_guest_page; ++idx) {
        pages_[static_cast<size_t>(idx)].committed  = false;
        pages_[static_cast<size_t>(idx)].protection = PageProtection::None;
    }

    const uint64_t host_start = align_down(aligned_start, host_page_size_);
    const uint64_t host_end   = align_up(aligned_end, host_page_size_);

    for (uint64_t hp = host_start; hp < host_end; hp += host_page_size_) {
        const uint64_t sub_first = hp / kGuestPageSize;
        const uint64_t sub_last  = (hp + host_page_size_ - 1u) / kGuestPageSize;

        bool any_subpage_committed = false;
        PageProtection remaining_prot = PageProtection::None;
        for (uint64_t s = sub_first; s <= sub_last && s < kGuestPageCount; ++s) {
            if (pages_[static_cast<size_t>(s)].committed) {
                any_subpage_committed = true;
                remaining_prot = max_protection(remaining_prot, pages_[static_cast<size_t>(s)].protection);
            }
        }

        if (!any_subpage_committed) {
            void* reset_ptr = ::mmap(
                base_ + hp,
                static_cast<size_t>(host_page_size_),
                PROT_NONE,
                MAP_PRIVATE | MAP_ANON | MAP_FIXED,
                -1,
                0);
            if (reset_ptr == MAP_FAILED) {
                rollback_affected();
                return false;
            }
        } else {
            // Another 4 KB guest subpage inside this 16 KB host page stays
            // committed. Temporarily lift the host page to RW to zero the full
            // aligned 4 KB guest range (clipped to this host page), then restore
            // the protection needed by the remaining committed subpages.
            const bool need_temp_rw =
                (protection_rank(remaining_prot) < protection_rank(PageProtection::ReadWrite));
            if (need_temp_rw) {
                if (::mprotect(base_ + hp, static_cast<size_t>(host_page_size_),
                               to_posix_prot(PageProtection::ReadWrite)) != 0) {
                    rollback_affected();
                    return false;
                }
            }

            const uint64_t slice_start = std::max(aligned_start, hp);
            const uint64_t slice_end   = std::min(aligned_end, hp + host_page_size_);
            if (slice_end > slice_start) {
                std::memset(base_ + slice_start, 0, static_cast<size_t>(slice_end - slice_start));
            }

            if (::mprotect(base_ + hp, static_cast<size_t>(host_page_size_),
                           to_posix_prot(remaining_prot)) != 0) {
                rollback_affected();
                return false;
            }
        }
    }

    return true;
}

GuestPageState GuestMemory::page_state(uint64_t guest_addr) const {
    if (base_ == nullptr || guest_addr >= kGuestAddressSpaceSize) {
        return GuestPageState{false, false, PageProtection::None};
    }
    const uint64_t idx = guest_addr / kGuestPageSize;
    return pages_[static_cast<size_t>(idx)];
}

uint8_t* GuestMemory::try_translate_range(uint64_t guest_addr, uint64_t size) noexcept {
    if (base_ == nullptr || guest_addr >= kGuestAddressSpaceSize ||
        size > kGuestAddressSpaceSize - guest_addr) {
        return nullptr;
    }
    return base_ + guest_addr;
}

const uint8_t* GuestMemory::try_translate_range(uint64_t guest_addr, uint64_t size) const noexcept {
    if (base_ == nullptr || guest_addr >= kGuestAddressSpaceSize ||
        size > kGuestAddressSpaceSize - guest_addr) {
        return nullptr;
    }
    return base_ + guest_addr;
}

template <typename T>
T GuestMemory::load_be(uint64_t guest_addr) const {
    const uint8_t* ptr = try_translate_range(guest_addr, sizeof(T));
    if (ptr == nullptr) {
        abort_oob_access("load", guest_addr, sizeof(T));
    }
    T raw{};
    std::memcpy(&raw, ptr, sizeof(T));
    return ByteSwap(raw);
}

template <typename T>
void GuestMemory::store_be(uint64_t guest_addr, T value) {
    uint8_t* ptr = try_translate_range(guest_addr, sizeof(T));
    if (ptr == nullptr) {
        abort_oob_access("store", guest_addr, sizeof(T));
    }
    const T swapped = ByteSwap(value);
    std::memcpy(ptr, &swapped, sizeof(T));
}

uint8_t GuestMemory::load_u8(uint64_t guest_addr) const {
    const uint8_t* ptr = try_translate_range(guest_addr, sizeof(uint8_t));
    if (ptr == nullptr) {
        abort_oob_access("load_u8", guest_addr, sizeof(uint8_t));
    }
    uint8_t val = 0u;
    std::memcpy(&val, ptr, sizeof(uint8_t));
    return ByteSwap(val);
}

uint16_t GuestMemory::load_u16(uint64_t guest_addr) const {
    return load_be<uint16_t>(guest_addr);
}

uint32_t GuestMemory::load_u32(uint64_t guest_addr) const {
    return load_be<uint32_t>(guest_addr);
}

uint64_t GuestMemory::load_u64(uint64_t guest_addr) const {
    return load_be<uint64_t>(guest_addr);
}

float GuestMemory::load_f32(uint64_t guest_addr) const {
    const uint32_t bits = load_be<uint32_t>(guest_addr);
    float out = 0.0f;
    std::memcpy(&out, &bits, sizeof(float));
    return out;
}

double GuestMemory::load_f64(uint64_t guest_addr) const {
    const uint64_t bits = load_be<uint64_t>(guest_addr);
    double out = 0.0;
    std::memcpy(&out, &bits, sizeof(double));
    return out;
}

void GuestMemory::store_u8(uint64_t guest_addr, uint8_t value) {
    uint8_t* ptr = try_translate_range(guest_addr, sizeof(uint8_t));
    if (ptr == nullptr) {
        abort_oob_access("store_u8", guest_addr, sizeof(uint8_t));
    }
    const uint8_t swapped = ByteSwap(value);
    std::memcpy(ptr, &swapped, sizeof(uint8_t));
}

void GuestMemory::store_u16(uint64_t guest_addr, uint16_t value) {
    store_be<uint16_t>(guest_addr, value);
}

void GuestMemory::store_u32(uint64_t guest_addr, uint32_t value) {
    store_be<uint32_t>(guest_addr, value);
}

void GuestMemory::store_u64(uint64_t guest_addr, uint64_t value) {
    store_be<uint64_t>(guest_addr, value);
}

void GuestMemory::store_f32(uint64_t guest_addr, float value) {
    uint32_t bits = 0u;
    std::memcpy(&bits, &value, sizeof(float));
    store_be<uint32_t>(guest_addr, bits);
}

void GuestMemory::store_f64(uint64_t guest_addr, double value) {
    uint64_t bits = 0u;
    std::memcpy(&bits, &value, sizeof(double));
    store_be<uint64_t>(guest_addr, bits);
}

} // namespace lanoire::kernel
