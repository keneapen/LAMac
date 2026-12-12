#pragma once

#include <cstdint>

#include "kernel/guest_memory.h"

namespace lanoire::kernel {

struct FunctionTableConfig {
    uint64_t image_base{0u};
    uint64_t image_size{0u};
    uint64_t code_base{0u};
    uint64_t code_size{0u};
};

// Manages the PPC_LOOKUP_FUNC function-pointer table placed in host memory
// inside the 4 GB GuestMemory reservation right after the image:
//   base + image_base + image_size + (guest_addr - code_base) * 2
// Because this sits in host memory inside the 4 GB virtual reservation rather
// than guest RAM, it is outside the 512 MB guest physical RAM budget.
class FunctionLookupTable {
public:
    FunctionLookupTable() = default;

    bool init(GuestMemory& mem, const FunctionTableConfig& cfg);
    void reset() noexcept;

    bool is_initialized() const noexcept { return mem_ != nullptr && initialized_; }

    uint64_t table_guest_offset() const noexcept;
    uint64_t table_size_bytes() const noexcept;

    bool set_function(uint32_t guest_addr, uintptr_t host_func_ptr);
    uintptr_t get_function(uint32_t guest_addr) const;

private:
    static uint64_t table_size_bytes_for(uint64_t code_size) noexcept;
    bool slot_offset(uint32_t guest_addr, uint64_t& out_guest_offset) const noexcept;

    GuestMemory* mem_{nullptr};
    FunctionTableConfig cfg_{};
    bool initialized_{false};
};

} // namespace lanoire::kernel
