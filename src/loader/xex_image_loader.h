#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "kernel/func_table.h"
#include "kernel/guest_memory.h"
#include "loader/xex_stfs_meta.h"

namespace lanoire::loader {

struct RecompiledFunctionEntry {
    uint32_t guest_addr{0u};
    uintptr_t host_func_ptr{0u};
};

struct XexImageLoadConfig {
    uint64_t code_base{0u};
    uint64_t code_size{0u};
    bool init_function_table{true};
    bool register_entry_point{true};
    uintptr_t entry_point_host_func{0u};
    std::vector<RecompiledFunctionEntry> functions{};
};

struct XexImageLoadResult {
    bool ok{false};
    uint32_t image_base{0u};
    uint32_t image_size{0u};
    uint32_t entry_point{0u};
    bool has_entry_point{false};
    std::size_t copied_bytes{0u};
    std::size_t registered_functions{0u};
    std::string detail{};
};

XexImageLoadResult map_xex2_image_to_guest(const ContainerMetadata& meta,
                                         const uint8_t* image_bytes,
                                         std::size_t image_byte_count,
                                         kernel::GuestMemory& mem,
                                         kernel::FunctionLookupTable* func_table = nullptr,
                                         const XexImageLoadConfig& cfg = {});

} // namespace lanoire::loader
