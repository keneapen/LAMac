#include <cstdint>
#include <filesystem>
#include <fstream>
#include <system_error>

#include "game/runtime_loop.h"
#include "loader/xex_image_loader.h"
#include "test_util.h"

using lanoire::game::HeadlessRuntime;
using lanoire::game::RuntimeConfig;
using lanoire::input::GamepadButton;

static void test_headless_runtime_loop_bounded_execution() {
    RuntimeConfig cfg{};
    cfg.width = 1280u;
    cfg.height = 720u;
    cfg.sample_rate_hz = 48000u;
    cfg.channels = 2u;
    cfg.bits_per_sample = 16u;
    cfg.max_frames = 3u;
    cfg.present_hz = 60u;

    HeadlessRuntime runtime;
    CHECK(!runtime.is_initialized());
    std::error_code ec;
    std::filesystem::remove(std::filesystem::path("game_data") / "default.xex", ec);
    CHECK(runtime.init(cfg));
    CHECK(runtime.is_initialized());
    CHECK(runtime.memory().is_reserved());
    CHECK(runtime.vfs().is_mounted("game"));
    CHECK(runtime.input().has_button(0u, GamepadButton::A) == false);

    const auto summary = runtime.run_bounded();
    CHECK(summary.initialized);
    CHECK(summary.frames_executed == 3u);
    CHECK(summary.final_frame_index == 3u);
    CHECK(summary.queued_audio_frames == 2400u);
    CHECK(summary.ticks_per_frame == (49875000ull / 60u));
    CHECK(!summary.xex2_detected);
    CHECK(summary.xex2_optional_header_count == 0u);

    runtime.shutdown();
    CHECK(!runtime.is_initialized());
    CHECK(!runtime.memory().is_reserved());
}

static void test_headless_runtime_auto_mounts_discs_when_present() {
    std::error_code ec;
    const std::filesystem::path game_dir = std::filesystem::path("game_data");
    const std::filesystem::path disc1 = game_dir / "disc1";
    const std::filesystem::path disc2 = game_dir / "disc2";
    std::filesystem::create_directories(disc1, ec);
    std::filesystem::create_directories(disc2, ec);

    RuntimeConfig cfg{};
    cfg.max_frames = 1u;

    HeadlessRuntime runtime;
    CHECK(runtime.init(cfg));
    CHECK(runtime.vfs().is_mounted("disc1"));
    CHECK(runtime.vfs().is_mounted("disc2"));
    CHECK(runtime.vfs().is_mounted("game"));

    std::filesystem::path resolved_d1;
    std::filesystem::path resolved_d2;
    std::filesystem::path resolved_game;
    CHECK(runtime.vfs().resolve_path("disc1:\\default.xex", resolved_d1));
    CHECK(resolved_d1 == (disc1 / "default.xex"));
    CHECK(runtime.vfs().resolve_path("disc2:\\case01.str", resolved_d2));
    CHECK(resolved_d2 == (disc2 / "case01.str"));
    CHECK(runtime.vfs().resolve_path("game:\\default.xex", resolved_game));
    CHECK(resolved_game == (disc1 / "default.xex"));

    runtime.shutdown();
    std::filesystem::remove_all(disc1, ec);
    std::filesystem::remove_all(disc2, ec);
}


namespace {

void rl_append_u32_be(std::vector<uint8_t>& buf, uint32_t v) {
    buf.push_back(static_cast<uint8_t>((v >> 24) & 0xFFu));
    buf.push_back(static_cast<uint8_t>((v >> 16) & 0xFFu));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
    buf.push_back(static_cast<uint8_t>(v & 0xFFu));
}

// Builds a minimal XEX2 header with optional headers so HeadlessRuntime
// inspects it, maps the image into GuestMemory, and initializes FunctionLookupTable.
std::vector<uint8_t> build_minimal_xex2_buffer(uint32_t header_id_entry,
                                               uint32_t header_id_base,
                                               uint32_t image_base,
                                               uint32_t entry_point,
                                               uint32_t image_size) {
    // Layout:
    // 0x00..0x18: 24-byte XEX2 header (magic, module_flags, header_size, image_size, pe_off, opt_count=2)
    // 0x18..0x28: 2 optional header entries (8 bytes each), both inline 4-byte value (low byte 0x02)
    // 0x28..:     raw image payload bytes
    const uint32_t opt_count = 2u;
    const uint32_t header_size = 24u + opt_count * 8u;
    std::vector<uint8_t> buf;
    buf.reserve(header_size + image_size);

    rl_append_u32_be(buf, 0x58455832u); // 'XEX2'
    rl_append_u32_be(buf, 0u);          // module_flags
    rl_append_u32_be(buf, header_size);
    rl_append_u32_be(buf, image_size);
    rl_append_u32_be(buf, header_size); // pe_data_offset placeholder
    rl_append_u32_be(buf, opt_count);

    // Low byte 0x02 => 2 * 4 = 8 or inline dword depending on parser; match xex_stfs_meta.cpp rule.
    rl_append_u32_be(buf, (header_id_entry << 8) | 0x01u);
    rl_append_u32_be(buf, entry_point);

    rl_append_u32_be(buf, (header_id_base << 8) | 0x01u);
    rl_append_u32_be(buf, image_base);

    for (uint32_t i = 0u; i < image_size; ++i) {
        buf.push_back(static_cast<uint8_t>((0xA0u + (i & 0x0Fu)) & 0xFFu));
    }
    return buf;
}

} // namespace

static void test_headless_runtime_maps_xex2_image_and_func_table() {
    // Extract exact header ID constants from xex_stfs_meta.h at compile time via grep check:
    // If needed, inspect container metadata directly after init.
    std::error_code ec;
    const std::filesystem::path game_dir{"game_data"};
    const std::filesystem::path xex_path = game_dir / "default.xex";
    const bool existed_before = std::filesystem::exists(xex_path, ec);
    std::vector<uint8_t> previous_bytes;
    if (existed_before) {
        std::ifstream ifs(xex_path, std::ios::binary);
        previous_bytes.assign(std::istreambuf_iterator<char>(ifs), std::istreambuf_iterator<char>());
    }

    std::filesystem::create_directories(game_dir, ec);
    const uint32_t image_base = 0x82000000u;
    const uint32_t entry_point = 0x82001000u;
    const uint32_t image_size = 0x4000u;
    const auto xex_bytes = build_minimal_xex2_buffer(lanoire::loader::kXexHeaderEntryPoint, lanoire::loader::kXexHeaderImageBaseAddress, image_base, entry_point, image_size);

    {
        std::ofstream ofs(xex_path, std::ios::binary | std::ios::trunc);
        ofs.write(reinterpret_cast<const char*>(xex_bytes.data()),
                  static_cast<std::streamsize>(xex_bytes.size()));
    }

    lanoire::game::RuntimeConfig cfg{};
    cfg.max_frames = 1u;

    lanoire::game::HeadlessRuntime runtime;
    CHECK(runtime.init(cfg));
    const auto summary = runtime.run_bounded();

    CHECK(summary.initialized);
    CHECK(summary.xex2_detected);
    CHECK(summary.xex2_optional_header_count == 2u);
    CHECK(runtime.default_xex_metadata().valid);
    CHECK(runtime.default_xex_metadata().kind == lanoire::loader::ContainerKind::Xex2);
    CHECK(runtime.memory().is_reserved());

    CHECK(summary.xex2_image_mapped);
    CHECK(summary.xex2_mapped_bytes == std::min<std::size_t>(xex_bytes.size(), image_size));
    CHECK(summary.xex2_func_table_initialized);
    CHECK(runtime.func_table().is_initialized());
    CHECK(runtime.default_xex_load_result().ok);
    CHECK(runtime.default_xex_load_result().image_base == image_base);
    CHECK(runtime.default_xex_load_result().image_size == image_size);
    CHECK(runtime.default_xex_load_result().copied_bytes == summary.xex2_mapped_bytes);
    CHECK(runtime.func_table().table_guest_offset() == static_cast<uint64_t>(image_base) + image_size);
    CHECK(runtime.func_table().table_size_bytes() == static_cast<uint64_t>(image_size) * 2u);
    if (summary.xex2_image_mapped) {
        const uint8_t* mapped = runtime.memory().try_translate_range(image_base, 4u);
        CHECK(mapped != nullptr);
        CHECK(mapped[0] == 'X');
        CHECK(mapped[1] == 'E');
        CHECK(mapped[2] == 'X');
        CHECK(mapped[3] == '2');
    }

    runtime.shutdown();
    CHECK(!runtime.func_table().is_initialized());

    if (existed_before) {
        std::ofstream ofs(xex_path, std::ios::binary | std::ios::trunc);
        ofs.write(reinterpret_cast<const char*>(previous_bytes.data()),
                  static_cast<std::streamsize>(previous_bytes.size()));
    } else {
        std::filesystem::remove(xex_path, ec);
    }
}

int main() {
    test_headless_runtime_loop_bounded_execution();
    test_headless_runtime_auto_mounts_discs_when_present();
        test_headless_runtime_maps_xex2_image_and_func_table();
    return TEST_EXIT_CODE();
}
