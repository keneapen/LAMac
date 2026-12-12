#if defined(__aarch64__) || defined(_M_ARM64)

.text
.p2align 4

// extern "C" void lanoire_fiber_switch_arm64(uint64_t* from_sp, uint64_t* to_sp)
// x0 = &from->saved_sp
// x1 = &to->saved_sp
//
// Frame layout pushed onto 'from' stack (160 bytes, 16-byte aligned):
//   [sp +   0..  79]: x19..x28 (10 x 8 = 80 bytes)
//   [sp +  80..  87]: x29 (fp)
//   [sp +  88..  95]: x30 (lr)
//   [sp +  96.. 159]: d8..d15  ( 8 x 8 = 64 bytes)
// Total = 160 bytes (divisible by 16).

.globl _lanoire_fiber_switch_arm64
.p2align 2
_lanoire_fiber_switch_arm64:
    sub sp, sp, #160

    stp x19, x20, [sp, #0]
    stp x21, x22, [sp, #16]
    stp x23, x24, [sp, #32]
    stp x25, x26, [sp, #48]
    stp x27, x28, [sp, #64]
    stp x29, x30, [sp, #80]

    stp d8,  d9,  [sp, #96]
    stp d10, d11, [sp, #112]
    stp d12, d13, [sp, #128]
    stp d14, d15, [sp, #144]

    mov x9, sp
    str x9, [x0]

    ldr x9, [x1]
    mov sp, x9

    ldp d8,  d9,  [sp, #96]
    ldp d10, d11, [sp, #112]
    ldp d12, d13, [sp, #128]
    ldp d14, d15, [sp, #144]

    ldp x19, x20, [sp, #0]
    ldp x21, x22, [sp, #16]
    ldp x23, x24, [sp, #32]
    ldp x25, x26, [sp, #48]
    ldp x27, x28, [sp, #64]
    ldp x29, x30, [sp, #80]

    add sp, sp, #160
    ret

// extern "C" void lanoire_fiber_trampoline_arm64(void)
// Entered via ret from _lanoire_fiber_switch_arm64 on a newly initialized fiber stack.
// Initial stack top holds:
//   [sp + 0]: entry function pointer (void (*)(void*)) in x19
//   [sp + 8]: user arg pointer (void*) in x20
.globl _lanoire_fiber_trampoline_arm64
.p2align 2
_lanoire_fiber_trampoline_arm64:
    mov x0, x20
    blr x19
    // If entry returns without yielding back, trap cleanly.
    brk #0

#endif
