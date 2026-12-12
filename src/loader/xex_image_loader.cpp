#include "loader/xex_image_loader.h"

#include <algorithm>
#include <cstring>

namespace lanoire::loader {

XexImageLoadResult map_xex2_image_to_guest(const ContainerMetadata& meta,
                                         const uint8_t* image_bytes,
                                         std::size_t image_byte_count,
                                         kernel::GuestMemory& mem,
                                         kernel::FunctionLookupTable* func_table,
                                         const XexImageLoadConfig& cfg) {
    XexImageLoadResult result{};

    if (!meta.valid || meta.kind != ContainerKind::Xex2) {
        result.detail = "Metadata is not a valid XEX2 container";
        return result;
    }

    if (!mem.is_reserved()) {
        result.detail = "GuestMemory is not reserved";
        return result;
    }

    uint32_t base_addr = 0u;
    if (!extract_xex2_image_base_address(meta, base_addr)) {
        result.detail = "Missing or invalid XEX2 image base address";
        return result;
    }

    uint64_t span64 = meta.xex_image_size;
    if (span64 == 0u) {
        span64 = static_cast<uint64_t>(image_byte_count);
    }
    if (span64 == 0u || span64 > 0xFFFFFFFFull) {
        result.detail = "Invalid XEX2 image size";
        return result;
    }

    const uint64_t base64 = static_cast<uint64_t>(base_addr);
    if (base64 + span64 > kernel::kGuestAddressSpaceSize) {
        result.detail = "XEX2 image exceeds guest address space";
        return result;
    }

    if (!mem.commit(base64, span64, kernel::PageProtection::ReadWrite)) {
        result.detail = "Failed to commit guest memory for XEX2 image";
        return result;
    }

    uint8_t* dst = mem.try_translate_range(base64, span64);
    if (dst == nullptr) {
        result.detail = "Failed to translate committed XEX2 image range";
        return result;
    }

    std::memset(dst, 0, static_cast<std::size_t>(span64));

    std::size_t to_copy = 0u;
    if (image_bytes != nullptr && image_byte_count > 0u) {
        to_copy = std::min<std::size_t>(image_byte_count, static_cast<std::size_t>(span64));
        std::memcpy(dst, image_bytes, to_copy);
    }

    uint32_t entry_pt = 0u;
    const bool has_entry = extract_xex2_entry_point(meta, entry_pt);

    if (func_table != nullptr) {
        if (cfg.init_function_table) {
            kernel::FunctionTableConfig ft_cfg{};
            ft_cfg.image_base = base64;
            ft_cfg.image_size = span64;
            ft_cfg.code_base = (cfg.code_base != 0u) ? cfg.code_base : base64;
            ft_cfg.code_size = (cfg.code_size != 0u) ? cfg.code_size : span64;
            if (!func_table->init(mem, ft_cfg)) {
                func_table->reset();
                result.detail = "Failed to initialize FunctionLookupTable";
                return result;
            }
        }

        if (!func_table->is_initialized()) {
            func_table->reset();
            result.detail = "FunctionLookupTable is not initialized";
            return result;
        }

        if (cfg.register_entry_point && has_entry && cfg.entry_point_host_func != 0u) {
            if (func_table->set_function(entry_pt, cfg.entry_point_host_func)) {
                ++result.registered_functions;
            }
        }

        for (const auto& fn : cfg.functions) {
            if (fn.host_func_ptr == 0u) {
                continue;
            }
            if (func_table->set_function(fn.guest_addr, fn.host_func_ptr)) {
                ++result.registered_functions;
            }
        }
    }

    result.ok = true;
    result.image_base = base_addr;
    result.image_size = static_cast<uint32_t>(span64);
    result.entry_point = entry_pt;
    result.has_entry_point = has_entry;
    result.copied_bytes = to_copy;
    result.detail = "XEX2 image mapped into GuestMemory";
    return result;
}

} // namespace lanoire::loader
