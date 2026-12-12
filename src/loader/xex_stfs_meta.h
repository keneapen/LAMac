#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "kernel/vfs.h"

namespace lanoire::loader {

enum class ContainerKind : uint8_t {
    Unknown = 0,
    Xex2,
    StfsCon,
    StfsLive,
    StfsPirs,
};

struct XexOptionalHeaderEntry {
    uint32_t raw_key{0u};
    uint32_t header_id{0u};
    uint8_t key_low_byte{0u};
    uint32_t raw_value{0u};
    bool is_offset_from_header{false};
    uint32_t resolved_byte_length{0u};
    bool payload_in_bounds{false};
    std::vector<uint8_t> payload_bytes;
};

struct ContainerMetadata {
    bool valid{false};
    ContainerKind kind{ContainerKind::Unknown};
    uint32_t xex_module_flags{0u};
    uint32_t xex_header_size{0u};
    uint32_t xex_image_size{0u};
    uint32_t xex_optional_header_count{0u};
    std::vector<XexOptionalHeaderEntry> optional_headers;
    std::string detail;
};

struct DiscMountSpec {
    uint8_t disc_number{0u};
    std::string mount_name;
    std::filesystem::path host_dir;
};

ContainerMetadata inspect_container_bytes(const uint8_t* data, std::size_t size);

ContainerMetadata inspect_container_file(const std::filesystem::path& path,
                                         std::size_t max_bytes = 65536u);

const XexOptionalHeaderEntry* find_xex_optional_header(const ContainerMetadata& meta,
                                                       uint32_t header_id) noexcept;

bool mount_multi_disc_layout(kernel::VirtualFileSystem& vfs,
                             const std::vector<DiscMountSpec>& discs,
                             bool alias_disc1_to_game = true);


inline constexpr uint32_t kXexHeaderEntryPoint         = 0x00010100u;
inline constexpr uint32_t kXexHeaderExecutionInfo      = 0x00010101u;
inline constexpr uint32_t kXexHeaderImageBaseAddress   = 0x00010201u;

struct XexExecutionInfo {
    uint32_t media_id{0u};
    uint32_t version{0u};
    uint32_t base_version{0u};
    uint32_t title_id{0u};
    uint8_t platform{0u};
    uint8_t executable_table{0u};
    uint8_t disc_number{0u};
    uint8_t disc_count{0u};
    uint32_t savegame_id{0u};
};

bool extract_xex2_entry_point(const ContainerMetadata& meta, uint32_t& out_entry_point) noexcept;
bool extract_xex2_image_base_address(const ContainerMetadata& meta, uint32_t& out_base_address) noexcept;
bool extract_xex2_execution_info(const ContainerMetadata& meta, XexExecutionInfo& out_exec_info) noexcept;

} // namespace lanoire::loader
