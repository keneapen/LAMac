#pragma once

#include <cstdint>
#include <string_view>

namespace lanoire::graphics {

struct FramePresentStats {
    uint64_t frame_index{0u};
    uint32_t width{1280u};
    uint32_t height{720u};
    bool presented{false};
};

// Abstract graphics backend interface. Phase 4 starts with a headless/null
// backend so M1-M4 build and run without requiring a Xenos-to-MSL shader
// translator or Metal surface.
class RenderBackend {
public:
    virtual ~RenderBackend() = default;

    virtual std::string_view name() const noexcept = 0;
    virtual bool init(uint32_t width, uint32_t height) = 0;
    virtual void shutdown() noexcept = 0;
    virtual bool is_initialized() const noexcept = 0;

    virtual void begin_frame() = 0;
    virtual FramePresentStats end_frame() = 0;

    virtual uint64_t frame_count() const noexcept = 0;
    virtual uint32_t width() const noexcept = 0;
    virtual uint32_t height() const noexcept = 0;
};

class NullRenderBackend final : public RenderBackend {
public:
    NullRenderBackend() = default;
    ~NullRenderBackend() override { shutdown(); }

    std::string_view name() const noexcept override { return "null"; }
    bool init(uint32_t width, uint32_t height) override;
    void shutdown() noexcept override;
    bool is_initialized() const noexcept override { return initialized_; }

    void begin_frame() override;
    FramePresentStats end_frame() override;

    uint64_t frame_count() const noexcept override { return frame_count_; }
    uint32_t width() const noexcept override { return width_; }
    uint32_t height() const noexcept override { return height_; }

private:
    bool initialized_{false};
    bool in_frame_{false};
    uint32_t width_{0u};
    uint32_t height_{0u};
    uint64_t frame_count_{0u};
};

} // namespace lanoire::graphics
