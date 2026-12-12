#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string_view>

#include "game/runtime_loop.h"
#include "recomp/stub_recomp.h"

namespace {

struct CliOptions {
    uint64_t max_frames{1u};
    std::filesystem::path xex_override{};
    bool ok{true};
};

CliOptions parse_args(int argc, char** argv) {
    CliOptions opts{};
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--max-frames" && i + 1 < argc) {
            char* end = nullptr;
            const unsigned long long val = std::strtoull(argv[++i], &end, 10);
            if (end == argv[i] || *end != '\0' || val == 0ull) {
                opts.ok = false;
                return opts;
            }
            opts.max_frames = static_cast<uint64_t>(val);
        } else if (arg == "--xex" && i + 1 < argc) {
            opts.xex_override = std::filesystem::path(argv[++i]);
        } else {
            opts.ok = false;
            return opts;
        }
    }
    return opts;
}

} // namespace

int main(int argc, char** argv) {
    const CliOptions opts = parse_args(argc, argv);
    if (!opts.ok) {
        std::fprintf(stderr, "Usage: lanoire_recomp_app [--max-frames N] [--xex path/to/default.xex]\n");
        return 2;
    }

    lanoire::game::RuntimeConfig cfg{};
    cfg.max_frames = opts.max_frames;

    lanoire::game::HeadlessRuntime runtime;
    if (!runtime.init(cfg)) {
        std::fprintf(stderr, "Failed to initialize L.A. Noire headless runtime\n");
        return 1;
    }

    if (!opts.xex_override.empty()) {
        const auto override_meta = lanoire::loader::inspect_container_file(opts.xex_override);
        std::printf("Override XEX (%s): valid=%s kind=%u opt_headers=%zu detail=\"%s\"\n",
                    opts.xex_override.c_str(),
                    override_meta.valid ? "yes" : "no",
                    static_cast<unsigned>(override_meta.kind),
                    override_meta.optional_headers.size(),
                    override_meta.detail.c_str());
    }

    const auto summary = runtime.run_bounded();
    std::printf(
        "L.A. Noire recomp scaffold (%s): frames=%llu audio_frames=%llu ticks/frame=%llu xex2=%s xex2_opt_headers=%zu entry=0x%08x base=0x%08x title=0x%08x disc=%u/%u\n",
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
