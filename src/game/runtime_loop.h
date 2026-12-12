#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "audio/audio_engine.h"
#include "graphics/render_backend.h"
#include "input/controller_state.h"
#include "kernel/func_table.h"
#include "kernel/guest_memory.h"
#include "kernel/timebase.h"
#include "kernel/vfs.h"
#include "loader/xex_image_loader.h"
#include "loader/xex_stfs_meta.h"

namespace lanoire::game {

struct RuntimeConfig {
    uint32_t width{1280u};
    uint32_t height{720u};
    uint32_t sample_rate_hz{48000u};
    uint16_t channels{2u};
    uint16_t bits_per_sample{16u};
    uint64_t max_frames{1u};
    uint64_t guest_tick_hz{30u};
    uint64_t present_hz{60u};
};

struct RuntimeSummary {
    bool initialized{false};
    uint64_t frames_executed{0u};
    uint64_t final_frame_index{0u};
    uint64_t queued_audio_frames{0u};
    uint64_t ticks_per_frame{0u};
    bool xex2_detected{false};
    std::size_t xex2_optional_header_count{0u};
    std::vector<uint32_t> xex2_optional_header_ids{};
    bool xex2_entry_point_valid{false};
    uint32_t xex2_entry_point{0u};
    bool xex2_image_base_valid{false};
    uint32_t xex2_image_base{0u};
    bool xex2_execution_info_valid{false};
    loader::XexExecutionInfo xex2_execution_info{};
    bool xex2_image_mapped{false};
    std::size_t xex2_mapped_bytes{0u};
    bool xex2_func_table_initialized{false};
};

// Orchestrates the headless runtime slice across memory, timebase, VFS,
// graphics, audio, controller input, and XEX/STFS container metadata.
class HeadlessRuntime {
public:
    HeadlessRuntime() = default;
    ~HeadlessRuntime() { shutdown(); }

    HeadlessRuntime(const HeadlessRuntime&) = delete;
    HeadlessRuntime& operator=(const HeadlessRuntime&) = delete;

    bool init(const RuntimeConfig& cfg);
    void shutdown() noexcept;
    bool is_initialized() const noexcept { return initialized_; }

    // Advances a single presentation frame and submits a slice of silent PCM.
    bool step_frame();

    // Runs up to cfg.max_frames frames and returns a summary.
    RuntimeSummary run_bounded();

    kernel::GuestMemory& memory() noexcept { return memory_; }
    kernel::FunctionLookupTable& func_table() noexcept { return func_table_; }
    const kernel::TimebaseClock& clock() const noexcept { return clock_; }
    graphics::NullRenderBackend& renderer() noexcept { return renderer_; }
    audio::NullAudioSink& audio() noexcept { return audio_; }
    input::InputManager& input() noexcept { return input_; }
    kernel::VirtualFileSystem& vfs() noexcept { return vfs_; }
    const loader::ContainerMetadata& default_xex_metadata() const noexcept { return xex_meta_; }
    const loader::XexImageLoadResult& default_xex_load_result() const noexcept { return xex_load_; }

private:
    RuntimeConfig cfg_{};
    bool initialized_{false};
    uint64_t frames_executed_{0u};

    kernel::GuestMemory memory_;
    kernel::FunctionLookupTable func_table_;
    kernel::TimebaseClock clock_;
    graphics::NullRenderBackend renderer_;
    audio::NullAudioSink audio_;
    input::InputManager input_;
    kernel::VirtualFileSystem vfs_;
    loader::ContainerMetadata xex_meta_{};
    loader::XexImageLoadResult xex_load_{};
};

} // namespace lanoire::game
