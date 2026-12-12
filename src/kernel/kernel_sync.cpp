#include "kernel/kernel_sync.h"

#include <algorithm>

namespace lanoire::kernel {

KernelEvent::KernelEvent(EventType type, bool initial_state)
    : type_(type), signaled_(initial_state) {}

void KernelEvent::set() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        signaled_ = true;
    }
    if (type_ == EventType::Notification) {
        cv_.notify_all();
    } else {
        cv_.notify_one();
    }
}

void KernelEvent::reset() {
    std::lock_guard<std::mutex> lock(mutex_);
    signaled_ = false;
}

bool KernelEvent::is_signaled() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return signaled_;
}

uint32_t KernelEvent::wait(uint32_t timeout_ms) {
    std::unique_lock<std::mutex> lock(mutex_);
    auto pred = [&]() { return signaled_; };

    if (timeout_ms == kWaitInfinite) {
        cv_.wait(lock, pred);
    } else {
        const auto dur = std::chrono::milliseconds(timeout_ms);
        if (!cv_.wait_for(lock, dur, pred)) {
            return kWaitTimeout;
        }
    }

    if (type_ == EventType::Synchronization) {
        signaled_ = false;
    }
    return kWaitSuccess;
}

KernelSemaphore::KernelSemaphore(int32_t initial_count, int32_t max_count)
    : count_(std::max<int32_t>(0, initial_count)),
      max_count_(std::max<int32_t>(1, max_count)) {
    if (count_ > max_count_) {
        count_ = max_count_;
    }
}

int32_t KernelSemaphore::release(int32_t release_count) {
    if (release_count <= 0) {
        return count();
    }
    int32_t prev = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        prev = count_;
        const int64_t next = static_cast<int64_t>(count_) + static_cast<int64_t>(release_count);
        count_ = static_cast<int32_t>(std::min<int64_t>(next, static_cast<int64_t>(max_count_)));
    }
    cv_.notify_all();
    return prev;
}

uint32_t KernelSemaphore::wait(uint32_t timeout_ms) {
    std::unique_lock<std::mutex> lock(mutex_);
    auto pred = [&]() { return count_ > 0; };

    if (timeout_ms == kWaitInfinite) {
        cv_.wait(lock, pred);
    } else {
        const auto dur = std::chrono::milliseconds(timeout_ms);
        if (!cv_.wait_for(lock, dur, pred)) {
            return kWaitTimeout;
        }
    }

    --count_;
    return kWaitSuccess;
}

int32_t KernelSemaphore::count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return count_;
}

void KernelCriticalSection::enter() {
    mutex_.lock();
}

bool KernelCriticalSection::try_enter() {
    return mutex_.try_lock();
}

void KernelCriticalSection::leave() {
    mutex_.unlock();
}

} // namespace lanoire::kernel
