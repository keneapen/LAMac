#include <array>
#include <cstdint>

#include "audio/audio_engine.h"
#include "graphics/render_backend.h"
#include "input/controller_state.h"
#include "test_util.h"

using lanoire::audio::AudioFormatSpec;
using lanoire::audio::NullAudioSink;
using lanoire::graphics::NullRenderBackend;
using lanoire::input::ControllerState;
using lanoire::input::GamepadButton;
using lanoire::input::InputManager;

static void test_null_render_backend_lifecycle() {
    NullRenderBackend renderer;
    CHECK(!renderer.is_initialized());
    CHECK(!renderer.init(0u, 720u));

    CHECK(renderer.init(1280u, 720u));
    CHECK(renderer.is_initialized());
    CHECK(renderer.name() == "null");
    CHECK(renderer.width() == 1280u);
    CHECK(renderer.height() == 720u);

    // Calling end_frame without begin_frame should not present.
    const auto bad_stats = renderer.end_frame();
    CHECK(!bad_stats.presented);
    CHECK(renderer.frame_count() == 0u);

    renderer.begin_frame();
    const auto f1 = renderer.end_frame();
    CHECK(f1.presented);
    CHECK(f1.frame_index == 1u);
    CHECK(renderer.frame_count() == 1u);

    renderer.begin_frame();
    const auto f2 = renderer.end_frame();
    CHECK(f2.presented);
    CHECK(f2.frame_index == 2u);
    CHECK(renderer.frame_count() == 2u);

    renderer.shutdown();
    CHECK(!renderer.is_initialized());
}

static void test_null_audio_sink_lifecycle() {
    NullAudioSink sink;
    CHECK(!sink.is_initialized());

    AudioFormatSpec bad_spec{0u, 2u, 16u};
    CHECK(!sink.init(bad_spec));

    AudioFormatSpec good_spec{48000u, 2u, 16u};
    CHECK(sink.init(good_spec));
    CHECK(sink.is_initialized());
    CHECK(sink.name() == "null_audio");

    std::array<int16_t, 8> pcm{1, -1, 2, -2, 3, -3, 4, -4};
    CHECK(sink.submit_pcm_frames(pcm.data(), 4u) == 4u);
    CHECK(sink.queued_frames() == 4u);

    sink.clear_queue();
    CHECK(sink.queued_frames() == 0u);

    sink.shutdown();
    CHECK(!sink.is_initialized());
}

static void test_input_manager_ports_and_buttons() {
    InputManager mgr;
    CHECK(!mgr.set_connected(4u, true));

    CHECK(mgr.set_connected(0u, true));
    mgr.set_button(0u, GamepadButton::A, true);
    mgr.set_button(0u, GamepadButton::RightShoulder, true);
    CHECK(mgr.has_button(0u, GamepadButton::A));
    CHECK(mgr.has_button(0u, GamepadButton::RightShoulder));
    CHECK(!mgr.has_button(0u, GamepadButton::B));

    ControllerState st{};
    st.connected = true;
    st.left_thumb_x = 16000;
    st.right_trigger = 200u;
    CHECK(mgr.set_state(0u, st));

    ControllerState read_back{};
    CHECK(mgr.get_state(0u, read_back));
    CHECK(read_back.connected);
    CHECK(read_back.left_thumb_x == 16000);
    CHECK(read_back.right_trigger == 200u);

    CHECK(mgr.set_connected(0u, false));
    CHECK(mgr.get_state(0u, read_back));
    CHECK(!read_back.connected);
    CHECK(read_back.buttons == 0u);
    CHECK(read_back.left_thumb_x == 0);

    mgr.reset();
    CHECK(!mgr.has_button(0u, GamepadButton::A));
}

int main() {
    test_null_render_backend_lifecycle();
    test_null_audio_sink_lifecycle();
    test_input_manager_ports_and_buttons();
    return TEST_EXIT_CODE();
}
