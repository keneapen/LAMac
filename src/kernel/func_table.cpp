#include "kernel/func_table.h"

#include <cstring>

namespace lanoire::kernel {

bool FunctionLookupTable::init(GuestMemory& mem, const FunctionTableConfig& cfg) {
    if (!mem.is_reserved() || cfg.code_size == 0u) {
        return false;
    }
    if (cfg.image_base > kGuestAddressSpaceSize ||
        cfg.image_size > kGuestAddressSpaceSize - cfg.image_base) {
        return false;
    }

    const uint64_t tbl_start = cfg.image_base + cfg.image_size;
    const uint64_t tbl_bytes = table_size_bytes_for(cfg.code_size);
    if (tbl_bytes == 0u || tbl_start > kGuestAddressSpaceSize - tbl_bytes) {
        return false;
    }

    if (!mem.commit(tbl_start, tbl_bytes, PageProtection::ReadWrite)) {
        return false;
    }

    mem_ = &mem;
    cfg_ = cfg;
    initialized_ = true;
    return true;
}

void FunctionLookupTable::reset() noexcept {
    mem_ = nullptr;
    cfg_ = FunctionTableConfig{};
    initialized_ = false;
}

uint64_t FunctionLookupTable::table_guest_offset() const noexcept {
    return cfg_.image_base + cfg_.image_size;
}

uint64_t FunctionLookupTable::table_size_bytes() const noexcept {
    return table_size_bytes_for(cfg_.code_size);
}

uint64_t FunctionLookupTable::table_size_bytes_for(uint64_t code_size) noexcept {
    if (code_size > (UINT64_MAX / 2u)) {
        return 0u;
    }
    return code_size * 2u;
}

bool FunctionLookupTable::slot_offset(uint32_t guest_addr, uint64_t& out_guest_offset) const noexcept {
    if (!initialized_ || mem_ == nullptr) {
        return false;
    }
    const uint64_t addr64 = static_cast<uint64_t>(guest_addr);
    if (addr64 < cfg_.code_base || addr64 >= cfg_.code_base + cfg_.code_size) {
        return false;
    }
    const uint64_t rel = (addr64 - cfg_.code_base) * 2u;
    const uint64_t base_off = table_guest_offset();
    if (rel > kGuestAddressSpaceSize - base_off ||
        sizeof(uintptr_t) > kGuestAddressSpaceSize - (base_off + rel)) {
        return false;
    }
    out_guest_offset = base_off + rel;
    return true;
}

bool FunctionLookupTable::set_function(uint32_t guest_addr, uintptr_t host_func_ptr) {
    uint64_t off = 0u;
    if (!slot_offset(guest_addr, off)) {
        return false;
    }
    uint8_t* dst = mem_->try_translate_range(off, sizeof(uintptr_t));
    if (dst == nullptr) {
        return false;
    }
    std::memcpy(dst, &host_func_ptr, sizeof(uintptr_t));
    return true;
}

uintptr_t FunctionLookupTable::get_function(uint32_t guest_addr) const {
    uint64_t off = 0u;
    if (!slot_offset(guest_addr, off)) {
        return 0u;
    }
    const uint8_t* src = mem_->try_translate_range(off, sizeof(uintptr_t));
    if (src == nullptr) {
        return 0u;
    }
    uintptr_t val = 0u;
    std::memcpy(&val, src, sizeof(uintptr_t));
    return val;
}

} // namespace lanoire::kernel
