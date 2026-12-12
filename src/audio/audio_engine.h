#pragma once

#include <cstdint>
#include <string_view>

namespace lanoire::audio {

struct AudioFormatSpec {
    uint32_t sample_rate_hz{48000u};
    uint16_t channels{2u};
    uint16_t bits_per_sample{16u};
};

// Abstract audio output and XMA stream sink interface. Concrete decoders
// (e.g. FFmpeg/libavcodec XMA decoding) and host audio output attach here.
class AudioSink {
public:
    virtual ~AudioSink() = default;

    virtual std::string_view name() const noexcept = 0;
    virtual bool init(const AudioFormatSpec& spec) = 0;
    virtual void shutdown() noexcept = 0;
    virtual bool is_initialized() const noexcept = 0;

    virtual uint64_t submit_pcm_frames(const int16_t* samples, uint64_t frame_count) = 0;
    virtual uint64_t queued_frames() const noexcept = 0;
    virtual void clear_queue() noexcept = 0;
};

class NullAudioSink final : public AudioSink {
public:
    NullAudioSink() = default;
    ~NullAudioSink() override { shutdown(); }

    std::string_view name() const noexcept override { return "null_audio"; }
    bool init(const AudioFormatSpec& spec) override;
    void shutdown() noexcept override;
    bool is_initialized() const noexcept override { return initialized_; }

    uint64_t submit_pcm_frames(const int16_t* samples, uint64_t frame_count) override;
    uint64_t queued_frames() const noexcept override { return queued_frames_; }
    void clear_queue() noexcept override { queued_frames_ = 0u; }

    const AudioFormatSpec& format() const noexcept { return spec_; }

private:
    bool initialized_{false};
    AudioFormatSpec spec_{};
    uint64_t queued_frames_{0u};
};

} // namespace lanoire::audio
