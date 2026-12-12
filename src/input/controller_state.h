#pragma once

#include <array>
#include <cstdint>

namespace lanoire::input {

inline constexpr std::size_t kMaxGuestControllers = 4u;

enum class GamepadButton : uint16_t {
    None          = 0u,
    DPadUp        = 1u << 0,
    DPadDown      = 1u << 1,
    DPadLeft      = 1u << 2,
    DPadRight     = 1u << 3,
    Start         = 1u << 4,
    Back          = 1u << 5,
    LeftThumb     = 1u << 6,
    RightThumb    = 1u << 7,
    LeftShoulder  = 1u << 8,
    RightShoulder = 1u << 9,
    A             = 1u << 10,
    B             = 1u << 11,
    X             = 1u << 12,
    Y             = 1u << 13
};

struct ControllerState {
    bool connected{false};
    uint16_t buttons{0u};
    uint8_t left_trigger{0u};
    uint8_t right_trigger{0u};
    int16_t left_thumb_x{0};
    int16_t left_thumb_y{0};
    int16_t right_thumb_x{0};
    int16_t right_thumb_y{0};
};

// Host-to-guest controller state manager for up to 4 Xbox 360 pads.
class InputManager {
public:
    InputManager() = default;

    void reset() noexcept;
    bool set_connected(std::size_t port, bool connected) noexcept;
    bool set_state(std::size_t port, const ControllerState& state) noexcept;
    bool get_state(std::size_t port, ControllerState& out_state) const noexcept;

    void set_button(std::size_t port, GamepadButton btn, bool pressed) noexcept;
    bool has_button(std::size_t port, GamepadButton btn) const noexcept;

private:
    std::array<ControllerState, kMaxGuestControllers> pads_{};
};

} // namespace lanoire::input
