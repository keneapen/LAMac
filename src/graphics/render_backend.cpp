#include "graphics/render_backend.h"

namespace lanoire::graphics {

bool NullRenderBackend::init(uint32_t width, uint32_t height) {
    if (width == 0u || height == 0u) {
        return false;
    }
    width_ = width;
    height_ = height;
    frame_count_ = 0u;
    in_frame_ = false;
    initialized_ = true;
    return true;
}

void NullRenderBackend::shutdown() noexcept {
    initialized_ = false;
    in_frame_ = false;
    width_ = 0u;
    height_ = 0u;
}

void NullRenderBackend::begin_frame() {
    if (!initialized_) {
        return;
    }
    in_frame_ = true;
}

FramePresentStats NullRenderBackend::end_frame() {
    FramePresentStats stats{};
    stats.width = width_;
    stats.height = height_;
    if (!initialized_ || !in_frame_) {
        stats.frame_index = frame_count_;
        stats.presented = false;
        return stats;
    }

    in_frame_ = false;
    ++frame_count_;
    stats.frame_index = frame_count_;
    stats.presented = true;
    return stats;
}

} // namespace lanoire::graphics
