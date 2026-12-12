#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

namespace lanoire::kernel {

inline constexpr std::size_t kDefaultFiberStackSize = 256u * 1024u; // 256 KB usable stack

class Fiber {
public:
    using EntryFunc = void (*)(void* arg);

    Fiber() = default;
    Fiber(EntryFunc entry, void* arg, std::size_t stack_size = kDefaultFiberStackSize);
    ~Fiber();

    Fiber(const Fiber&) = delete;
    Fiber& operator=(const Fiber&) = delete;
    Fiber(Fiber&& other) noexcept;
    Fiber& operator=(Fiber&& other) noexcept;

    bool valid() const noexcept { return saved_sp_ != 0u; }
    uint64_t* sp_slot() noexcept { return &saved_sp_; }
    const uint64_t* sp_slot() const noexcept { return &saved_sp_; }

    static void switch_to(Fiber& from, Fiber& to) noexcept;

private:
    struct GuardedStack {
        uint8_t* mapping_base{nullptr};
        std::size_t mapping_size{0u};
        uint8_t* stack_top{nullptr};
    };

    static GuardedStack allocate_guarded_stack(std::size_t usable_bytes);
    static void release_guarded_stack(GuardedStack& stack) noexcept;

    GuardedStack stack_{};
    uint64_t saved_sp_{0u};
};

} // namespace lanoire::kernel
