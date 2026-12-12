#include <cstdint>
#include <filesystem>
#include <fstream>
#include <vector>

#include "loader/xex_stfs_meta.h"
#include "loader/xex_image_loader.h"
#include "test_util.h"

using lanoire::kernel::VirtualFileSystem;
using lanoire::loader::ContainerKind;
using lanoire::loader::DiscMountSpec;
using lanoire::loader::find_xex_optional_header;
using lanoire::loader::inspect_container_bytes;
using lanoire::loader::inspect_container_file;
using lanoire::loader::mount_multi_disc_layout;

namespace {

void append_be32(std::vector<uint8_t>& buf, uint32_t v) {
    buf.push_back(static_cast<uint8_t>((v >> 24) & 0xFFu));
    buf.push_back(static_cast<uint8_t>((v >> 16) & 0xFFu));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
    buf.push_back(static_cast<uint8_t>(v & 0xFFu));
}

} // namespace

static void test_xex2_and_stfs_header_inspection() {
    std::vector<uint8_t> xex(24u, 0u);
    xex[0] = 'X';
    xex[1] = 'E';
    xex[2] = 'X';
    xex[3] = '2';
    xex[7] = 1u;
    xex[10] = 0x00u;
    xex[11] = 0x9Cu;
    xex[13] = 0x10u;

    const auto xex_meta = inspect_container_bytes(xex.data(), xex.size());
    CHECK(xex_meta.valid);
    CHECK(xex_meta.kind == ContainerKind::Xex2);
    CHECK(xex_meta.xex_module_flags == 1u);
    CHECK(xex_meta.xex_header_size == 0x9Cu);
    CHECK(xex_meta.xex_image_size == 0x100000u);
    CHECK(xex_meta.xex_optional_header_count == 0u);
    CHECK(xex_meta.optional_headers.empty());

    const uint8_t stfs_con[4] = {'C', 'O', 'N', ' '};
    CHECK(inspect_container_bytes(stfs_con, sizeof(stfs_con)).kind == ContainerKind::StfsCon);

    const uint8_t stfs_live[4] = {'L', 'I', 'V', 'E'};
    CHECK(inspect_container_bytes(stfs_live, sizeof(stfs_live)).kind == ContainerKind::StfsLive);

    const uint8_t stfs_pirs[4] = {'P', 'I', 'R', 'S'};
    CHECK(inspect_container_bytes(stfs_pirs, sizeof(stfs_pirs)).kind == ContainerKind::StfsPirs);
}

static void test_xex2_optional_header_entries_and_bounds() {
    std::vector<uint8_t> buf;
    buf.reserve(64u);

    const uint32_t opt_count = 3u;
    const uint32_t block_offset = 48u;

    append_be32(buf, 0x58455832u);
    append_be32(buf, 0x00000001u);
    append_be32(buf, 0x00000038u);
    append_be32(buf, 0x00200000u);
    append_be32(buf, 0x00000100u);
    append_be32(buf, opt_count);

    append_be32(buf, 0x00010001u);
    append_be32(buf, 0x0000000Au);

    append_be32(buf, 0x00020002u);
    append_be32(buf, 0x12345678u);

    append_be32(buf, 0x00030000u);
    append_be32(buf, block_offset);

    buf.resize(block_offset, 0u);
    append_be32(buf, 6u);
    const char tag[] = "L.A.No";
    buf.insert(buf.end(), tag, tag + 6);

    const auto meta = inspect_container_bytes(buf.data(), buf.size());
    CHECK(meta.valid);
    CHECK(meta.xex_optional_header_count == 3u);
    CHECK(meta.optional_headers.size() == 3u);

    const auto* e0 = find_xex_optional_header(meta, 0x000100u);
    CHECK(e0 != nullptr);
    CHECK(!e0->is_offset_from_header);
    CHECK(e0->resolved_byte_length == 1u);
    CHECK(e0->payload_in_bounds);

    const auto* e1 = find_xex_optional_header(meta, 0x000200u);
    CHECK(e1 != nullptr);
    CHECK(!e1->is_offset_from_header);
    CHECK(e1->resolved_byte_length == 8u);
    CHECK(e1->payload_in_bounds);

    const auto* e2 = find_xex_optional_header(meta, 0x000300u);
    CHECK(e2 != nullptr);
    CHECK(e2->is_offset_from_header);
    CHECK(e2->raw_value == block_offset);
    CHECK(e2->resolved_byte_length == 6u);
    CHECK(e2->payload_in_bounds);
    CHECK(e2->payload_bytes.size() == 6u);
    CHECK(e2->payload_bytes[0] == 'L');
    CHECK(e2->payload_bytes[5] == 'o');

    CHECK(find_xex_optional_header(meta, 0x999999u) == nullptr);

    std::vector<uint8_t> oob_buf;
    append_be32(oob_buf, 0x58455832u);
    append_be32(oob_buf, 0u);
    append_be32(oob_buf, 32u);
    append_be32(oob_buf, 0u);
    append_be32(oob_buf, 0u);
    append_be32(oob_buf, 1u);
    append_be32(oob_buf, 0x00040000u);
    append_be32(oob_buf, 9999u);
    const auto oob_meta = inspect_container_bytes(oob_buf.data(), oob_buf.size());
    CHECK(oob_meta.valid);
    const auto* e_oob = find_xex_optional_header(oob_meta, 0x000400u);
    CHECK(e_oob != nullptr);
    CHECK(e_oob->is_offset_from_header);
    CHECK(!e_oob->payload_in_bounds);
    CHECK(e_oob->payload_bytes.empty());
}

static void test_multi_disc_mount_and_file_inspection() {
    std::error_code ec;
    const auto tmp = std::filesystem::temp_directory_path() / "lanoire_phase5_test";
    std::filesystem::remove_all(tmp, ec);
    std::filesystem::create_directories(tmp / "disc1", ec);
    std::filesystem::create_directories(tmp / "disc2", ec);

    const auto xex_path = tmp / "disc1" / "default.xex";
    {
        std::ofstream ofs(xex_path, std::ios::binary);
        std::vector<uint8_t> data(24u, 0u);
        data[0] = 'X';
        data[1] = 'E';
        data[2] = 'X';
        data[3] = '2';
        ofs.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    }

    const auto file_meta = inspect_container_file(xex_path);
    CHECK(file_meta.valid);
    CHECK(file_meta.kind == ContainerKind::Xex2);

    VirtualFileSystem vfs;
    const std::vector<DiscMountSpec> discs = {
        DiscMountSpec{1u, "", tmp / "disc1"},
        DiscMountSpec{2u, "", tmp / "disc2"},
    };
    CHECK(mount_multi_disc_layout(vfs, discs, true));
    CHECK(vfs.is_mounted("disc1"));
    CHECK(vfs.is_mounted("disc2"));
    CHECK(vfs.is_mounted("game"));

    std::filesystem::path resolved;
    CHECK(vfs.resolve_path("game:\\default.xex", resolved));
    CHECK(resolved == xex_path);

    std::filesystem::remove_all(tmp, ec);
}


static void test_xex2_decoded_optional_header_helpers() {
    using lanoire::loader::XexExecutionInfo;
    using lanoire::loader::extract_xex2_entry_point;
    using lanoire::loader::extract_xex2_execution_info;
    using lanoire::loader::extract_xex2_image_base_address;
    using lanoire::loader::inspect_container_bytes;
    using lanoire::loader::kXexHeaderEntryPoint;
    using lanoire::loader::kXexHeaderExecutionInfo;
    using lanoire::loader::kXexHeaderImageBaseAddress;

    // 3 optional headers:
    // 0: Entry point (inline raw_value, key_low_byte = 0x01)
    // 1: Base address (inline raw_value, key_low_byte = 0x01)
    // 2: Execution info (offset-backed 24-byte block)
    const uint32_t opt_count = 3u;
    const uint32_t exec_offset = 24u + (opt_count * 8u); // 48

    std::vector<uint8_t> buf;
    append_be32(buf, 0x58455832u); // XEX2 magic
    append_be32(buf, 0u);          // module flags
    append_be32(buf, 0x1000u);     // header size
    append_be32(buf, 0x20000u);    // image size
    append_be32(buf, 0u);          // padding / security offset placeholder
    append_be32(buf, opt_count);

    // Entry 0: entry point 0x82100000
    append_be32(buf, (kXexHeaderEntryPoint << 8) | 0x01u);
    append_be32(buf, 0x82100000u);

    // Entry 1: image base 0x82000000
    append_be32(buf, (kXexHeaderImageBaseAddress << 8) | 0x01u);
    append_be32(buf, 0x82000000u);

    // Entry 2: execution info at offset 48 (key_low_byte = 0x00)
    append_be32(buf, (kXexHeaderExecutionInfo << 8) | 0x00u);
    append_be32(buf, exec_offset);

    // Payload block at offset 48: 4-byte length (24) + 24 bytes execution info
    append_be32(buf, 24u);
    append_be32(buf, 0x11223344u); // media_id
    append_be32(buf, 0x00010002u); // version
    append_be32(buf, 0x00010000u); // base_version
    append_be32(buf, 0x5454082Bu); // title_id
    buf.push_back(0x00u);         // platform
    buf.push_back(0x01u);         // executable_table
    buf.push_back(0x01u);         // disc_number
    buf.push_back(0x03u);         // disc_count
    append_be32(buf, 0x00000000u); // savegame_id

    const auto meta = inspect_container_bytes(buf.data(), buf.size());
    CHECK(meta.valid);

    uint32_t entry_pt = 0u;
    uint32_t base_addr = 0u;
    XexExecutionInfo exec{};
    CHECK(extract_xex2_entry_point(meta, entry_pt));
    CHECK(entry_pt == 0x82100000u);
    CHECK(extract_xex2_image_base_address(meta, base_addr));
    CHECK(base_addr == 0x82000000u);
    CHECK(extract_xex2_execution_info(meta, exec));
    CHECK(exec.media_id == 0x11223344u);
    CHECK(exec.title_id == 0x5454082Bu);
    CHECK(exec.disc_number == 1u);
    CHECK(exec.disc_count == 3u);

    // Truncated execution info payload (e.g., 12 bytes instead of 24) must fail extraction
    std::vector<uint8_t> short_exec_buf(buf.begin(), buf.begin() + static_cast<long>(exec_offset));
    append_be32(short_exec_buf, 12u);
    for (uint32_t i = 0u; i < 12u; ++i) {
        short_exec_buf.push_back(static_cast<uint8_t>(i));
    }
    const auto short_meta = inspect_container_bytes(short_exec_buf.data(), short_exec_buf.size());
    XexExecutionInfo bad_exec{};
    CHECK(!extract_xex2_execution_info(short_meta, bad_exec));
}

static void dummy_recomp_entry() {}
static void dummy_recomp_helper() {}

static void test_xex2_image_mapping_and_func_table() {
    std::vector<uint8_t> buf;
    buf.reserve(64u);

    const uint32_t kXexHeaderEntryPoint = 0x00010100u;
    const uint32_t kXexHeaderImageBaseAddress = 0x00010201u;
    const uint32_t opt_count = 2u;

    append_be32(buf, 0x58455832u); // XEX2 magic
    append_be32(buf, 0u);          // module flags
    append_be32(buf, 0x1000u);     // header size
    append_be32(buf, 0x4000u);     // image size (16 KB)
    append_be32(buf, 0u);          // security offset placeholder
    append_be32(buf, opt_count);

    append_be32(buf, (kXexHeaderEntryPoint << 8) | 0x01u);
    append_be32(buf, 0x02000100u);

    append_be32(buf, (kXexHeaderImageBaseAddress << 8) | 0x01u);
    append_be32(buf, 0x02000000u);

    const ::lanoire::loader::ContainerMetadata meta =
        ::lanoire::loader::inspect_container_bytes(buf.data(), buf.size());
    CHECK(meta.valid);
    CHECK(meta.kind == ::lanoire::loader::ContainerKind::Xex2);

    ::lanoire::kernel::GuestMemory mem;
    CHECK(mem.reserve());

    ::lanoire::kernel::FunctionLookupTable func_table;
    ::lanoire::loader::XexImageLoadConfig cfg{};
    cfg.code_base = 0x02000000u;
    cfg.code_size = 0x4000u;
    cfg.register_entry_point = true;
    cfg.entry_point_host_func = reinterpret_cast<uintptr_t>(&dummy_recomp_entry);
    cfg.functions.push_back(::lanoire::loader::RecompiledFunctionEntry{
        0x02000200u,
        reinterpret_cast<uintptr_t>(&dummy_recomp_helper),
    });

    const uint8_t payload[4] = {0xDEu, 0xADu, 0xBEu, 0xEFu};
    const ::lanoire::loader::XexImageLoadResult res =
        ::lanoire::loader::map_xex2_image_to_guest(meta, payload, sizeof(payload), mem, &func_table, cfg);

    CHECK(res.ok);
    CHECK(res.image_base == 0x02000000u);
    CHECK(res.image_size == 0x4000u);
    CHECK(res.has_entry_point);
    CHECK(res.entry_point == 0x02000100u);
    CHECK(res.copied_bytes == 4u);
    CHECK(res.registered_functions == 2u);

    const uint8_t* mapped = mem.try_translate_range(0x02000000u, 4u);
    CHECK(mapped != nullptr);
    if (mapped != nullptr) {
        CHECK(mapped[0] == 0xDEu);
        CHECK(mapped[1] == 0xADu);
        CHECK(mapped[2] == 0xBEu);
        CHECK(mapped[3] == 0xEFu);
    }

    CHECK(func_table.is_initialized());
    CHECK(func_table.get_function(0x02000100u) == reinterpret_cast<uintptr_t>(&dummy_recomp_entry));
    CHECK(func_table.get_function(0x02000200u) == reinterpret_cast<uintptr_t>(&dummy_recomp_helper));

    mem.release();
}

int main() {
    test_xex2_and_stfs_header_inspection();
    test_xex2_optional_header_entries_and_bounds();
    test_multi_disc_mount_and_file_inspection();
        test_xex2_decoded_optional_header_helpers();
        test_xex2_image_mapping_and_func_table();
    return TEST_EXIT_CODE();
}
