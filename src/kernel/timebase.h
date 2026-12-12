#pragma once

#include <cstdint>

namespace lanoire::kernel {

// Xbox 360 kernel timebase is 49.875 MHz (399,000,000 / 8 Hz).
inline constexpr uint64_t kGuestTimebaseFreqHz = 49875000ull;
inline constexpr uint64_t kNsPerSec          = 1000000000ull;

struct GuestClockState {
    uint64_t timebase_freq_hz{kGuestTimebaseFreqHz};
    uint64_t guest_tick_hz{30u};
    uint64_t present_hz{60u};
};

class TimebaseClock {
public:
    TimebaseClock();

    void reset();
    uint64_t now_ticks() const noexcept;
    uint64_t elapsed_ticks() const noexcept;

    static uint64_t ns_to_ticks(uint64_t ns) noexcept;
    static uint64_t ticks_to_ns(uint64_t ticks) noexcept;
    static uint64_t ticks_for_hz(uint64_t hz) noexcept;

    uint64_t freq_hz() const noexcept { return freq_hz_; }

private:
    static uint64_t host_now_ns() noexcept;

    uint64_t freq_hz_{kGuestTimebaseFreqHz};
    uint64_t start_ns_{0u};
    uint64_t last_ns_{0u};
    uint64_t accumulated_ticks_{0u};
    uint64_t remainder_ns_{0u};
};

} // namespace lanoire::kernel
