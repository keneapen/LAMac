#pragma once

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>

namespace lanoire::kernel {

enum class EventType : uint8_t {
    Notification = 0, // Manual-reset semantics (stays signaled until reset)
    Synchronization   // Auto-reset semantics (clears on wait release)
};

inline constexpr uint32_t kWaitSuccess  = 0u;
inline constexpr uint32_t kWaitTimeout  = 258u; // STATUS_TIMEOUT
inline constexpr uint32_t kWaitInfinite = 0xFFFFFFFFu;

class KernelEvent {
public:
    explicit KernelEvent(EventType type = EventType::Notification, bool initial_state = false);

    EventType type() const noexcept { return type_; }

    void set();
    void reset();
    bool is_signaled() const;

    // Returns kWaitSuccess when signaled, or kWaitTimeout when timeout_ms elapses.
    uint32_t wait(uint32_t timeout_ms = kWaitInfinite);

private:
    EventType type_{EventType::Notification};
    bool signaled_{false};
    mutable std::mutex mutex_;
    std::condition_variable cv_;
};

class KernelSemaphore {
public:
    explicit KernelSemaphore(int32_t initial_count = 0, int32_t max_count = 1);

    int32_t release(int32_t release_count = 1);
    uint32_t wait(uint32_t timeout_ms = kWaitInfinite);
    int32_t count() const;

private:
    int32_t count_{0};
    int32_t max_count_{1};
    mutable std::mutex mutex_;
    std::condition_variable cv_;
};

class KernelCriticalSection {
public:
    KernelCriticalSection() = default;

    void enter();
    bool try_enter();
    void leave();

private:
    std::recursive_mutex mutex_;
};

} // namespace lanoire::kernel
