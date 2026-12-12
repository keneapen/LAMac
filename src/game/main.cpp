#include <cstdio>

#include "game/runtime_loop.h"
#include "recomp/stub_recomp.h"

int main() {
    lanoire::game::RuntimeConfig cfg{};
    cfg.max_frames = 1u;

    lanoire::game::HeadlessRuntime runtime;
    if (!runtime.init(cfg)) {
        std::fprintf(stderr, "Failed to initialize L.A. Noire headless runtime\n");
        return 1;
    }

    const auto summary = runtime.run_bounded();
    std::printf(
        "L.A. Noire recomp scaffold (%s): frames=%llu audio_frames=%llu ticks/frame=%llu "
        "xex2=%s xex2_opt_headers=%zu entry=0x%08x base=0x%08x title=0x%08x disc=%u/%u\n",
        "stub",
        static_cast<unsigned long long>(summary.frames_executed),
        static_cast<unsigned long long>(summary.queued_audio_frames),
        static_cast<unsigned long long>(summary.ticks_per_frame),
        summary.xex2_detected ? "yes" : "no",
        summary.xex2_optional_header_count,
        summary.xex2_entry_point_valid ? summary.xex2_entry_point : 0u,
        summary.xex2_image_base_valid ? summary.xex2_image_base : 0u,
        summary.xex2_execution_info_valid ? summary.xex2_execution_info.title_id : 0u,
        summary.xex2_execution_info_valid ? static_cast<unsigned>(summary.xex2_execution_info.disc_number) : 0u,
        summary.xex2_execution_info_valid ? static_cast<unsigned>(summary.xex2_execution_info.disc_count) : 0u);

    runtime.shutdown();
    return 0;
}
