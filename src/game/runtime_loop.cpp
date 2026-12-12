#include "game/runtime_loop.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

namespace lanoire::game {

namespace {

constexpr uint64_t kInitialGuestCommitBytes = 0x100000ull; // 1 MB initial scratch

std::filesystem::path find_default_xex(const std::filesystem::path& game_dir) {
    std::error_code ec;
    const std::filesystem::path direct = game_dir / "default.xex";
    if (std::filesystem::exists(direct, ec) && std::filesystem::is_regular_file(direct, ec)) {
        return direct;
    }
    const std::filesystem::path disc1 = game_dir / "disc1" / "default.xex";
    if (std::filesystem::exists(disc1, ec) && std::filesystem::is_regular_file(disc1, ec)) {
        return disc1;
    }
    return {};
}

std::vector<uint8_t> read_file_bytes(const std::filesystem::path& path) {
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) {
        return {};
    }
    const std::streamsize size = ifs.tellg();
    if (size <= 0) {
        return {};
    }
    std::vector<uint8_t> data(static_cast<std::size_t>(size));
    ifs.seekg(0, std::ios::beg);
    if (!ifs.read(reinterpret_cast<char*>(data.data()), size)) {
        return {};
    }
    return data;
}

} // namespace

bool HeadlessRuntime::init(const RuntimeConfig& cfg) {
    if (initialized_) {
        shutdown();
    }

    cfg_ = cfg;
    frames_executed_ = 0u;
    xex_meta_ = {};
    xex_load_ = {};

    if (!memory_.reserve()) {
        shutdown();
        return false;
    }
    if (!memory_.commit(0u, kInitialGuestCommitBytes, kernel::PageProtection::ReadWrite)) {
        shutdown();
        return false;
    }

    clock_.reset();

    if (!renderer_.init(cfg_.width, cfg_.height)) {
        shutdown();
        return false;
    }

    audio::AudioFormatSpec spec{};
    spec.sample_rate_hz = cfg_.sample_rate_hz;
    spec.channels = cfg_.channels;
    spec.bits_per_sample = cfg_.bits_per_sample;
    if (!audio_.init(spec)) {
        shutdown();
        return false;
    }

    input_.reset();
    input_.set_connected(0u, true);

    std::error_code ec;
    const std::filesystem::path game_dir = std::filesystem::path("game_data");
    const std::filesystem::path save_dir = std::filesystem::path("save_data");
    std::filesystem::create_directories(game_dir, ec);
    std::filesystem::create_directories(save_dir, ec);

    vfs_.mount("game", game_dir);
    vfs_.mount("save", save_dir);

    std::vector<loader::DiscMountSpec> discs;
    for (uint8_t d = 1u; d <= 3u; ++d) {
        const std::string disc_name = "disc" + std::to_string(d);
        const std::filesystem::path disc_path = game_dir / disc_name;
        if (std::filesystem::exists(disc_path, ec) && std::filesystem::is_directory(disc_path, ec)) {
            discs.push_back(loader::DiscMountSpec{d, disc_name, disc_path});
        }
    }
    if (!discs.empty()) {
        loader::mount_multi_disc_layout(vfs_, discs, true);
    }

    const std::filesystem::path xex_path = find_default_xex(game_dir);
    if (!xex_path.empty()) {
        xex_meta_ = loader::inspect_container_file(xex_path);
        if (xex_meta_.valid && xex_meta_.kind == loader::ContainerKind::Xex2) {
            const std::vector<uint8_t> xex_bytes = read_file_bytes(xex_path);
            if (!xex_bytes.empty()) {
                xex_load_ = loader::map_xex2_image_to_guest(
                    xex_meta_, xex_bytes.data(), xex_bytes.size(), memory_, &func_table_);
            }
        }
    }

    initialized_ = true;
    return true;
}

void HeadlessRuntime::shutdown() noexcept {
    if (!initialized_ && !memory_.is_reserved() && !func_table_.is_initialized() &&
        !audio_.is_initialized() && !renderer_.is_initialized()) {
        return;
    }

    vfs_.unmount("game");
    vfs_.unmount("save");
    vfs_.unmount("disc1");
    vfs_.unmount("disc2");
    vfs_.unmount("disc3");

    input_.reset();
    audio_.shutdown();
    renderer_.shutdown();
    func_table_.reset();
    memory_.release();
    xex_meta_ = {};
    xex_load_ = {};
    frames_executed_ = 0u;
    initialized_ = false;
}

bool HeadlessRuntime::step_frame() {
    if (!initialized_) {
        return false;
    }

    const uint64_t fps = std::max<uint64_t>(1u, cfg_.present_hz);
    const uint64_t frame_samples = std::max<uint64_t>(1u, cfg_.sample_rate_hz / fps);
    const uint64_t total_samples = frame_samples * std::max<uint16_t>(1u, cfg_.channels);

    std::vector<int16_t> silent(static_cast<std::size_t>(total_samples), 0);
    audio_.submit_pcm_frames(silent.data(), frame_samples);

    renderer_.begin_frame();
    renderer_.end_frame();

    ++frames_executed_;
    return true;
}

RuntimeSummary HeadlessRuntime::run_bounded() {
    RuntimeSummary summary{};
    summary.initialized = initialized_;
    if (!initialized_) {
        return summary;
    }

    for (uint64_t i = 0u; i < cfg_.max_frames; ++i) {
        if (!step_frame()) {
            break;
        }
    }

    const uint64_t fps = std::max<uint64_t>(1u, cfg_.present_hz);
    summary.frames_executed = frames_executed_;
    summary.final_frame_index = frames_executed_;
    summary.queued_audio_frames = audio_.queued_frames();
    summary.ticks_per_frame = kernel::TimebaseClock::ticks_for_hz(fps);
    summary.xex2_detected = (xex_meta_.kind == loader::ContainerKind::Xex2);
    summary.xex2_optional_header_count = xex_meta_.optional_headers.size();
    summary.xex2_optional_header_ids.reserve(xex_meta_.optional_headers.size());
    for (const auto& hdr : xex_meta_.optional_headers) {
        summary.xex2_optional_header_ids.push_back(hdr.header_id);
    }
    summary.xex2_entry_point_valid =
        loader::extract_xex2_entry_point(xex_meta_, summary.xex2_entry_point);
    summary.xex2_image_base_valid =
        loader::extract_xex2_image_base_address(xex_meta_, summary.xex2_image_base);
    summary.xex2_execution_info_valid =
        loader::extract_xex2_execution_info(xex_meta_, summary.xex2_execution_info);
    summary.xex2_image_mapped = xex_load_.ok;
    summary.xex2_mapped_bytes = xex_load_.copied_bytes;
    summary.xex2_func_table_initialized = func_table_.is_initialized();
    return summary;
}

} // namespace lanoire::game
