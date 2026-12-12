#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <vector>

#include "byteswap.h"

namespace lanoire::kernel {

inline constexpr uint64_t kGuestAddressSpaceSize = 0x100000000ull; // 4 GB
inline constexpr uint64_t kGuestPhysicalRamSize  = 0x20000000ull;  // 512 MB (Xbox 360)
inline constexpr uint64_t kGuestPageSize         = 0x1000ull;      // 4 KB guest page
inline constexpr uint64_t kGuestPageCount        = kGuestAddressSpaceSize / kGuestPageSize;

enum class PageProtection : uint8_t {
    None = 0,
    Read,
    ReadWrite,
    ReadExecute
};

struct GuestPageState {
    bool reserved{false};
    bool committed{false};
    PageProtection protection{PageProtection::None};
};

// Flat 4 GB guest virtual address space backed by mmap(PROT_NONE | MAP_NORESERVE)
// and tracked at 4 KB guest page granularity while committing at host page
// granularity (16 KB on Apple Silicon).
// TODO(M2/M3): Map Xbox 360 virtual regions and physical heap mirrors once
// verified against Xenia's memory map and the L.A. Noire XEX.
class GuestMemory {
public:
    GuestMemory();
    ~GuestMemory();

    GuestMemory(const GuestMemory&) = delete;
    GuestMemory& operator=(const GuestMemory&) = delete;
    GuestMemory(GuestMemory&&) noexcept;
    GuestMemory& operator=(GuestMemory&&) noexcept;

    bool reserve();
    void release();

    bool is_reserved() const noexcept { return base_ != nullptr; }
    uint8_t* host_base() const noexcept { return base_; }
    uint64_t host_page_size() const noexcept { return host_page_size_; }

    // Rejects PageProtection::None (use decommit() instead so committed vs.
    // uncommitted state remains unambiguous).
    bool commit(uint64_t guest_addr, uint64_t size, PageProtection prot);
    bool decommit(uint64_t guest_addr, uint64_t size);

    GuestPageState page_state(uint64_t guest_addr) const;

    // Unchecked, fast translation (identical policy in Debug and Release).
    uint8_t* translate(uint64_t guest_addr) noexcept { return base_ + guest_addr; }
    const uint8_t* translate(uint64_t guest_addr) const noexcept { return base_ + guest_addr; }

    uint8_t* translate_range(uint64_t guest_addr, [[maybe_unused]] uint64_t size) noexcept {
        return base_ + guest_addr;
    }
    const uint8_t* translate_range(uint64_t guest_addr, [[maybe_unused]] uint64_t size) const noexcept {
        return base_ + guest_addr;
    }

    // Bounds-checked translation (identical policy in Debug and Release).
    uint8_t* try_translate_range(uint64_t guest_addr, uint64_t size) noexcept;
    const uint8_t* try_translate_range(uint64_t guest_addr, uint64_t size) const noexcept;

    // Big-endian typed loads and stores (reusing ByteSwap from XenonUtils/byteswap.h).
    // Aborts on out-of-range access in both Debug and Release.
    uint8_t  load_u8(uint64_t guest_addr) const;
    uint16_t load_u16(uint64_t guest_addr) const;
    uint32_t load_u32(uint64_t guest_addr) const;
    uint64_t load_u64(uint64_t guest_addr) const;
    float    load_f32(uint64_t guest_addr) const;
    double   load_f64(uint64_t guest_addr) const;

    void store_u8(uint64_t guest_addr, uint8_t value);
    void store_u16(uint64_t guest_addr, uint16_t value);
    void store_u32(uint64_t guest_addr, uint32_t value);
    void store_u64(uint64_t guest_addr, uint64_t value);
    void store_f32(uint64_t guest_addr, float value);
    void store_f64(uint64_t guest_addr, double value);

private:
    static uint64_t align_down(uint64_t value, uint64_t align) noexcept;
    static uint64_t align_up(uint64_t value, uint64_t align) noexcept;
    static int to_posix_prot(PageProtection prot) noexcept;
    static int protection_rank(PageProtection prot) noexcept;
    static PageProtection max_protection(PageProtection a, PageProtection b) noexcept;

    template <typename T>
    T load_be(uint64_t guest_addr) const;

    template <typename T>
    void store_be(uint64_t guest_addr, T value);

    uint8_t* base_{nullptr};
    uint64_t host_page_size_{0x4000ull}; // Default 16 KB on Apple Silicon; queried at runtime.
    std::vector<GuestPageState> pages_;
};

template <typename T>
class GuestPtr {
public:
    using value_type = T;

    GuestPtr() = default;
    GuestPtr(GuestMemory* mem, uint32_t addr) noexcept : mem_(mem), addr_(addr) {}

    uint32_t addr() const noexcept { return addr_; }
    GuestMemory* memory() const noexcept { return mem_; }
    explicit operator bool() const noexcept { return addr_ != 0u; }

    GuestPtr operator+(int64_t offset) const noexcept {
        return GuestPtr(mem_, static_cast<uint32_t>(static_cast<int64_t>(addr_) + offset * static_cast<int64_t>(sizeof(T))));
    }

    GuestPtr operator-(int64_t offset) const noexcept {
        return GuestPtr(mem_, static_cast<uint32_t>(static_cast<int64_t>(addr_) - offset * static_cast<int64_t>(sizeof(T))));
    }

    int64_t operator-(const GuestPtr& other) const noexcept {
        return (static_cast<int64_t>(addr_) - static_cast<int64_t>(other.addr_)) / static_cast<int64_t>(sizeof(T));
    }

    GuestPtr& operator+=(int64_t offset) noexcept {
        *this = *this + offset;
        return *this;
    }

    GuestPtr& operator-=(int64_t offset) noexcept {
        *this = *this - offset;
        return *this;
    }

    GuestPtr& operator++() noexcept {
        *this += 1;
        return *this;
    }

    GuestPtr operator++(int) noexcept {
        GuestPtr prev = *this;
        ++(*this);
        return prev;
    }

    GuestPtr& operator--() noexcept {
        *this -= 1;
        return *this;
    }

    GuestPtr operator--(int) noexcept {
        GuestPtr prev = *this;
        --(*this);
        return prev;
    }

    bool operator==(const GuestPtr& rhs) const noexcept { return mem_ == rhs.mem_ && addr_ == rhs.addr_; }
    bool operator!=(const GuestPtr& rhs) const noexcept { return !(*this == rhs); }
    bool operator<(const GuestPtr& rhs) const noexcept { return addr_ < rhs.addr_; }
    bool operator<=(const GuestPtr& rhs) const noexcept { return addr_ <= rhs.addr_; }
    bool operator>(const GuestPtr& rhs) const noexcept { return addr_ > rhs.addr_; }
    bool operator>=(const GuestPtr& rhs) const noexcept { return addr_ >= rhs.addr_; }

    T load() const {
        if constexpr (sizeof(T) == 1) {
            return static_cast<T>(mem_->load_u8(addr_));
        } else if constexpr (sizeof(T) == 2) {
            return static_cast<T>(mem_->load_u16(addr_));
        } else if constexpr (sizeof(T) == 4) {
            if constexpr (std::is_floating_point_v<T>) {
                return static_cast<T>(mem_->load_f32(addr_));
            } else {
                return static_cast<T>(mem_->load_u32(addr_));
            }
        } else if constexpr (sizeof(T) == 8) {
            if constexpr (std::is_floating_point_v<T>) {
                return static_cast<T>(mem_->load_f64(addr_));
            } else {
                return static_cast<T>(mem_->load_u64(addr_));
            }
        }
    }

    void store(T value) const {
        if constexpr (sizeof(T) == 1) {
            mem_->store_u8(addr_, static_cast<uint8_t>(value));
        } else if constexpr (sizeof(T) == 2) {
            mem_->store_u16(addr_, static_cast<uint16_t>(value));
        } else if constexpr (sizeof(T) == 4) {
            if constexpr (std::is_floating_point_v<T>) {
                mem_->store_f32(addr_, static_cast<float>(value));
            } else {
                mem_->store_u32(addr_, static_cast<uint32_t>(value));
            }
        } else if constexpr (sizeof(T) == 8) {
            if constexpr (std::is_floating_point_v<T>) {
                mem_->store_f64(addr_, static_cast<double>(value));
            } else {
                mem_->store_u64(addr_, static_cast<uint64_t>(value));
            }
        }
    }

private:
    GuestMemory* mem_{nullptr};
    uint32_t addr_{0u};
};

} // namespace lanoire::kernel
