#include "input/controller_state.h"

namespace lanoire::input {

void InputManager::reset() noexcept {
    pads_.fill(ControllerState{});
}

bool InputManager::set_connected(std::size_t port, bool connected) noexcept {
    if (port >= kMaxGuestControllers) {
        return false;
    }
    pads_[port].connected = connected;
    if (!connected) {
        pads_[port].buttons = 0u;
        pads_[port].left_trigger = 0u;
        pads_[port].right_trigger = 0u;
        pads_[port].left_thumb_x = 0;
        pads_[port].left_thumb_y = 0;
        pads_[port].right_thumb_x = 0;
        pads_[port].right_thumb_y = 0;
    }
    return true;
}

bool InputManager::set_state(std::size_t port, const ControllerState& state) noexcept {
    if (port >= kMaxGuestControllers) {
        return false;
    }
    pads_[port] = state;
    return true;
}

bool InputManager::get_state(std::size_t port, ControllerState& out_state) const noexcept {
    if (port >= kMaxGuestControllers) {
        return false;
    }
    out_state = pads_[port];
    return true;
}

void InputManager::set_button(std::size_t port, GamepadButton btn, bool pressed) noexcept {
    if (port >= kMaxGuestControllers) {
        return;
    }
    const auto mask = static_cast<uint16_t>(btn);
    if (pressed) {
        pads_[port].buttons = static_cast<uint16_t>(pads_[port].buttons | mask);
    } else {
        pads_[port].buttons = static_cast<uint16_t>(pads_[port].buttons & ~mask);
    }
}

bool InputManager::has_button(std::size_t port, GamepadButton btn) const noexcept {
    if (port >= kMaxGuestControllers) {
        return false;
    }
    const auto mask = static_cast<uint16_t>(btn);
    return (pads_[port].buttons & mask) == mask;
}

} // namespace lanoire::input
