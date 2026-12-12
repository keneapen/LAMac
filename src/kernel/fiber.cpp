#include "kernel/fiber.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/mman.h>
#include <unistd.h>

extern "C" {
void lanoire_fiber_switch_arm64(uint64_t* from_sp, uint64_t* to_sp);
void lanoire_fiber_trampoline_arm64(void);
}

namespace lanoire::kernel {

namespace {

std::size_t host_page_bytes() noexcept {
    const long sz = ::sysconf(_SC_PAGESIZE);
    return (sz > 0) ? static_cast<std::size_t>(sz) : 0x4000u;
}

std::size_t align_up_size(std::size_t value, std::size_t align) noexcept {
    return (value + align - 1u) & ~(align - 1u);
}

} // namespace

Fiber::GuardedStack Fiber::allocate_guarded_stack(std::size_t usable_bytes) {
    const std::size_t page_sz = host_page_bytes();
    const std::size_t body_sz = align_up_size(usable_bytes, page_sz);
    // One guard page below stack body + one guard page above stack top.
    const std::size_t total_sz = body_sz + (2u * page_sz);

    void* raw = ::mmap(nullptr, total_sz, PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANON, -1, 0);
    if (raw == MAP_FAILED) {
        return GuardedStack{};
    }

    auto* base = static_cast<uint8_t*>(raw);
    if (::mprotect(base, page_sz, PROT_NONE) != 0 ||
        ::mprotect(base + page_sz + body_sz, page_sz, PROT_NONE) != 0) {
        ::munmap(base, total_sz);
        return GuardedStack{};
    }

    return GuardedStack{base, total_sz, base + page_sz + body_sz};
}

void Fiber::release_guarded_stack(GuardedStack& stack) noexcept {
    if (stack.mapping_base != nullptr && stack.mapping_size != 0u) {
        ::munmap(stack.mapping_base, stack.mapping_size);
    }
    stack.mapping_base = nullptr;
    stack.mapping_size = 0u;
    stack.stack_top = nullptr;
}

Fiber::Fiber(EntryFunc entry, void* arg, std::size_t stack_size) {
    if (entry == nullptr) {
        return;
    }

    stack_ = allocate_guarded_stack(stack_size);
    if (stack_.stack_top == nullptr) {
        return;
    }

    // Reserve 16 bytes at the top of usable stack for initial x19 (entry) and x20 (arg),
    // then lay out the exact 160-byte context frame expected by _lanoire_fiber_switch_arm64.
    uintptr_t top = reinterpret_cast<uintptr_t>(stack_.stack_top);
    top &= ~static_cast<uintptr_t>(0xFu);
    top -= 16u;

    auto* boot_slots = reinterpret_cast<uint64_t*>(top);
    const auto entry_u64 = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(entry));
    const auto arg_u64   = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(arg));
    const auto tramp_u64 = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(&lanoire_fiber_trampoline_arm64));

    boot_slots[0] = entry_u64;
    boot_slots[1] = arg_u64;

    top -= 160u;
    std::memset(reinterpret_cast<void*>(top), 0, 160u);

    auto* frame = reinterpret_cast<uint64_t*>(top);
    // x19 -> slot 0, x20 -> slot 1, x30 (lr) -> slot 11 (offset 88 / 8 = 11)
    frame[0]  = entry_u64;
    frame[1]  = arg_u64;
    frame[11] = tramp_u64;

    saved_sp_ = static_cast<uint64_t>(top);
}

Fiber::~Fiber() {
    release_guarded_stack(stack_);
    saved_sp_ = 0u;
}

Fiber::Fiber(Fiber&& other) noexcept
    : stack_(other.stack_),
      saved_sp_(other.saved_sp_) {
    other.stack_ = GuardedStack{};
    other.saved_sp_ = 0u;
}

Fiber& Fiber::operator=(Fiber&& other) noexcept {
    if (this != &other) {
        release_guarded_stack(stack_);
        stack_ = other.stack_;
        saved_sp_ = other.saved_sp_;
        other.stack_ = GuardedStack{};
        other.saved_sp_ = 0u;
    }
    return *this;
}

void Fiber::switch_to(Fiber& from, Fiber& to) noexcept {
    if (to.saved_sp_ == 0u || &from == &to) {
        return;
    }
    lanoire_fiber_switch_arm64(&from.saved_sp_, &to.saved_sp_);
}

} // namespace lanoire::kernel
