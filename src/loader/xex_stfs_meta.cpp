#include "loader/xex_stfs_meta.h"

#include <algorithm>
#include <fstream>
#include <vector>

namespace lanoire::loader {

namespace {

constexpr uint32_t kXex2Magic = 0x58455832u;
constexpr uint32_t kStfsConMagic = 0x434F4E20u;
constexpr uint32_t kStfsLiveMagic = 0x4C495645u;
constexpr uint32_t kStfsPirsMagic = 0x50495253u;

constexpr std::size_t kXex2MinHeaderBytes = 24u;
constexpr std::size_t kXex2OptionalEntryBytes = 8u;
constexpr std::size_t kXex2OptionalHeaderTableOffset = 24u;

uint32_t read_be32(const uint8_t* p) noexcept {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

bool parse_xex2_optional_headers(const uint8_t* data,
                                 std::size_t size,
                                 ContainerMetadata& out) {
    out.optional_headers.clear();

    const uint64_t table_start = kXex2OptionalHeaderTableOffset;
    const uint64_t table_bytes =
        static_cast<uint64_t>(out.xex_optional_header_count) * kXex2OptionalEntryBytes;

    if (table_start + table_bytes > static_cast<uint64_t>(size)) {
        out.detail = "XEX2 optional header table exceeds buffer size";
        return false;
    }

    out.optional_headers.reserve(out.xex_optional_header_count);

    for (uint32_t i = 0u; i < out.xex_optional_header_count; ++i) {
        const std::size_t entry_off =
            static_cast<std::size_t>(table_start + static_cast<uint64_t>(i) * kXex2OptionalEntryBytes);

        XexOptionalHeaderEntry entry{};
        entry.raw_key = read_be32(data + entry_off);
        entry.header_id = entry.raw_key >> 8;
        entry.key_low_byte = static_cast<uint8_t>(entry.raw_key & 0xFFu);
        entry.raw_value = read_be32(data + entry_off + 4u);
        entry.is_offset_from_header = (entry.key_low_byte == 0x00u);

        if (entry.is_offset_from_header) {
            const uint64_t block_offset = static_cast<uint64_t>(entry.raw_value);
            if (block_offset + sizeof(uint32_t) <= static_cast<uint64_t>(size)) {
                const uint32_t payload_len =
                    read_be32(data + static_cast<std::size_t>(block_offset));
                entry.resolved_byte_length = payload_len;
                const uint64_t payload_start = block_offset + sizeof(uint32_t);
                const uint64_t payload_end = payload_start + static_cast<uint64_t>(payload_len);
                if (payload_end <= static_cast<uint64_t>(size)) {
                    entry.payload_in_bounds = true;
                    entry.payload_bytes.assign(
                        data + static_cast<std::size_t>(payload_start),
                        data + static_cast<std::size_t>(payload_end));
                }
            }
        } else if (entry.key_low_byte == 0x01u) {
            entry.resolved_byte_length = 4u;
            entry.payload_in_bounds = true;
        } else {
            entry.resolved_byte_length = static_cast<uint32_t>(entry.key_low_byte) * 4u;
            entry.payload_in_bounds = true;
        }

        out.optional_headers.push_back(std::move(entry));
    }

    return true;
}

} // namespace

ContainerMetadata inspect_container_bytes(const uint8_t* data, std::size_t size) {
    ContainerMetadata meta{};
    if (data == nullptr || size < sizeof(uint32_t)) {
        meta.detail = "Buffer too small or null";
        return meta;
    }

    const uint32_t magic = read_be32(data);
    if (magic == kXex2Magic) {
        if (size < kXex2MinHeaderBytes) {
            meta.kind = ContainerKind::Xex2;
            meta.detail = "XEX2 header truncated";
            return meta;
        }
        meta.kind = ContainerKind::Xex2;
        meta.xex_module_flags = read_be32(data + 4u);
        meta.xex_header_size = read_be32(data + 8u);
        meta.xex_image_size = read_be32(data + 12u);
        meta.xex_optional_header_count = read_be32(data + 20u);

        if (!parse_xex2_optional_headers(data, size, meta)) {
            return meta;
        }

        meta.valid = true;
        meta.detail = "XEX2 container header";
        return meta;
    }

    if (magic == kStfsConMagic || magic == kStfsLiveMagic || magic == kStfsPirsMagic) {
        meta.valid = true;
        if (magic == kStfsConMagic) {
            meta.kind = ContainerKind::StfsCon;
            meta.detail = "STFS CON package";
        } else if (magic == kStfsLiveMagic) {
            meta.kind = ContainerKind::StfsLive;
            meta.detail = "STFS LIVE package";
        } else {
            meta.kind = ContainerKind::StfsPirs;
            meta.detail = "STFS PIRS package";
        }
        return meta;
    }

    meta.detail = "Unrecognized container magic";
    return meta;
}

ContainerMetadata inspect_container_file(const std::filesystem::path& path,
                                         std::size_t max_bytes) {
    ContainerMetadata meta{};
    std::error_code ec;
    if (!std::filesystem::exists(path, ec) || !std::filesystem::is_regular_file(path, ec)) {
        meta.detail = "File does not exist or is not a regular file";
        return meta;
    }

    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) {
        meta.detail = "Failed to open container file";
        return meta;
    }

    const std::size_t capped = std::min<std::size_t>(max_bytes, 4u * 1024u * 1024u);
    std::vector<uint8_t> buf(capped);
    ifs.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
    const std::size_t read_count = static_cast<std::size_t>(ifs.gcount());
    return inspect_container_bytes(buf.data(), read_count);
}

const XexOptionalHeaderEntry* find_xex_optional_header(const ContainerMetadata& meta,
                                                       uint32_t header_id) noexcept {
    for (const auto& entry : meta.optional_headers) {
        if (entry.header_id == header_id) {
            return &entry;
        }
    }
    return nullptr;
}

bool mount_multi_disc_layout(kernel::VirtualFileSystem& vfs,
                             const std::vector<DiscMountSpec>& discs,
                             bool alias_disc1_to_game) {
    if (discs.empty()) {
        return false;
    }

    bool any_mounted = false;
    for (const auto& disc : discs) {
        if (disc.disc_number == 0u || disc.host_dir.empty()) {
            continue;
        }
        const std::string name =
            disc.mount_name.empty() ? ("disc" + std::to_string(disc.disc_number)) : disc.mount_name;
        if (vfs.mount(name, disc.host_dir)) {
            any_mounted = true;
            if (alias_disc1_to_game && disc.disc_number == 1u) {
                vfs.mount("game", disc.host_dir);
            }
        }
    }
    return any_mounted;
}


namespace {

bool extract_xex2_u32_header(const ContainerMetadata& meta,
                             uint32_t header_id,
                             uint32_t& out_value) noexcept {
    const XexOptionalHeaderEntry* entry = find_xex_optional_header(meta, header_id);
    if (entry == nullptr || !entry->payload_in_bounds) {
        return false;
    }

    if (!entry->is_offset_from_header) {
        if (entry->key_low_byte == 0x01u) {
            out_value = entry->raw_value;
            return true;
        }
        return false;
    }

    if (entry->payload_bytes.size() < sizeof(uint32_t)) {
        return false;
    }
    out_value = read_be32(entry->payload_bytes.data());
    return true;
}

} // namespace

bool extract_xex2_entry_point(const ContainerMetadata& meta, uint32_t& out_entry_point) noexcept {
    return extract_xex2_u32_header(meta, kXexHeaderEntryPoint, out_entry_point);
}

bool extract_xex2_image_base_address(const ContainerMetadata& meta,
                                     uint32_t& out_base_address) noexcept {
    return extract_xex2_u32_header(meta, kXexHeaderImageBaseAddress, out_base_address);
}

bool extract_xex2_execution_info(const ContainerMetadata& meta,
                                 XexExecutionInfo& out_exec_info) noexcept {
    constexpr std::size_t kExecutionInfoSize = 24u;
    const XexOptionalHeaderEntry* entry = find_xex_optional_header(meta, kXexHeaderExecutionInfo);
    if (entry == nullptr || !entry->is_offset_from_header || !entry->payload_in_bounds) {
        return false;
    }
    if (entry->payload_bytes.size() < kExecutionInfoSize) {
        return false;
    }

    const uint8_t* p = entry->payload_bytes.data();
    out_exec_info = XexExecutionInfo{
        read_be32(p + 0u),
        read_be32(p + 4u),
        read_be32(p + 8u),
        read_be32(p + 12u),
        p[16u],
        p[17u],
        p[18u],
        p[19u],
        read_be32(p + 20u),
    };
    return true;
}

} // namespace lanoire::loader
