#include "audio/audio_engine.h"

namespace lanoire::audio {

bool NullAudioSink::init(const AudioFormatSpec& spec) {
    if (spec.sample_rate_hz == 0u || spec.channels == 0u || spec.bits_per_sample == 0u) {
        return false;
    }
    spec_ = spec;
    queued_frames_ = 0u;
    initialized_ = true;
    return true;
}

void NullAudioSink::shutdown() noexcept {
    initialized_ = false;
    queued_frames_ = 0u;
    spec_ = AudioFormatSpec{};
}

uint64_t NullAudioSink::submit_pcm_frames(const int16_t* samples, uint64_t frame_count) {
    if (!initialized_ || samples == nullptr || frame_count == 0u) {
        return 0u;
    }
    queued_frames_ += frame_count;
    return frame_count;
}

} // namespace lanoire::audio
