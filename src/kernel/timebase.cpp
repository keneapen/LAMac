#include "kernel/timebase.h"

#include <mach/mach_time.h>
#include <pthread.h>

namespace lanoire::kernel {

namespace {

struct MachTimebaseScale {
    uint32_t numer{1u};
    uint32_t denom{1u};
};

MachTimebaseScale query_mach_timebase() noexcept {
    mach_timebase_info_data_t info{};
    if (::mach_timebase_info(&info) == KERN_SUCCESS && info.denom != 0u) {
        return MachTimebaseScale{info.numer, info.denom};
    }
    return MachTimebaseScale{1u, 1u};
}

const MachTimebaseScale& mach_scale() noexcept {
    static const MachTimebaseScale kScale = query_mach_timebase();
    return kScale;
}

uint64_t mul_div_u64(uint64_t value, uint64_t mul, uint64_t div) noexcept {
    const unsigned __int128 prod =
        static_cast<unsigned __int128>(value) * static_cast<unsigned __int128>(mul);
    return static_cast<uint64_t>(prod / static_cast<unsigned __int128>(div));
}

} // namespace

uint64_t TimebaseClock::host_now_ns() noexcept {
    const uint64_t abs_time = ::mach_absolute_time();
    const MachTimebaseScale& sc = mach_scale();
    return mul_div_u64(abs_time, sc.numer, sc.denom);
}

TimebaseClock::TimebaseClock() {
    reset();
}

void TimebaseClock::reset() {
    const uint64_t now = host_now_ns();
    start_ns_ = now;
    last_ns_ = now;
    accumulated_ticks_ = 0u;
    remainder_ns_ = 0u;
}

uint64_t TimebaseClock::now_ticks() const noexcept {
    const uint64_t now = host_now_ns();
    const uint64_t delta_ns = (now >= start_ns_) ? (now - start_ns_) : 0u;
    return ns_to_ticks(delta_ns);
}

uint64_t TimebaseClock::elapsed_ticks() const noexcept {
    const uint64_t now = host_now_ns();
    const uint64_t delta_ns = (now >= last_ns_) ? (now - last_ns_) : 0u;
    const unsigned __int128 num =
        static_cast<unsigned __int128>(delta_ns) * static_cast<unsigned __int128>(freq_hz_) +
        static_cast<unsigned __int128>(remainder_ns_);
    const uint64_t delta_ticks = static_cast<uint64_t>(num / kNsPerSec);
    return accumulated_ticks_ + delta_ticks;
}

uint64_t TimebaseClock::ns_to_ticks(uint64_t ns) noexcept {
    return mul_div_u64(ns, kGuestTimebaseFreqHz, kNsPerSec);
}

uint64_t TimebaseClock::ticks_to_ns(uint64_t ticks) noexcept {
    return mul_div_u64(ticks, kNsPerSec, kGuestTimebaseFreqHz);
}

uint64_t TimebaseClock::ticks_for_hz(uint64_t hz) noexcept {
    if (hz == 0u) {
        return 0u;
    }
    return kGuestTimebaseFreqHz / hz;
}

} // namespace lanoire::kernel
