# Feasibility Assessment — L.A. Noire Static Recompilation on macOS arm64

**Verdict: GO for scaffolding. M3 (recompiled code building on arm64) is the real feasibility gate.**
**Pinned `XenonRecomp` Submodule SHA:** `ddd128bcca99fe8bfbb99bea583c972351fa6ace` (`third_party/XenonRecomp`)
**Target Host:** macOS 14+, Apple Silicon arm64 (base M4 MacBook Air, 16 GB unified memory, fanless)
**Toolchain Verified:** Apple Clang 21.0.0 (`arm64-apple-darwin27.2.0`), CMake (via `/opt/homebrew/bin/cmake`), Ninja, Python 3.9.6

---

## 1. Upstream `XenonRecomp` Build & Compatibility Verification

`hedge-dev/XenonRecomp` (pinned at `third_party/XenonRecomp`) was cloned recursively (including `fmt`, `libmspack`, `simde`, `tiny-AES-c`, `tomlplusplus`, `xxHash`) and built on this host with Apple Clang 21.0.0 and Ninja:

- `XenonUtils`, `LibXenonAnalyse`, `XenonAnalyse`, and `XenonRecomp` all compiled and linked cleanly in Release mode.
- Upstream `XenonRecomp/CMakeLists.txt` already accounts for Apple toolchains:
  - `XENON_RECOMP_USE_ALIAS` is disabled when `APPLE` is true because Mach-O / Apple Clang does not support `__attribute__((alias(...)))` in the same manner as ELF/PE. Instead, `PPC_WEAK_FUNC` (`__attribute__((weak, noinline))`) is used for overridable PPC functions.
- Upstream `XenonUtils/xex_patcher.h` (`XexPatcher`) and `XenonRecomp` already include built-in `.xexp` title update patching (`patch_file_path` / `patched_file_path` in the `[main]` TOML table).

### Config Schema Observed (`XenonRecomp/recompiler_config.cpp`)
- `[main]`: `file_path`, `patch_file_path`, `patched_file_path`, `out_directory_path`, `switch_table_file_path`
- Optimization flags in `[main]`: `skip_lr`, `skip_msr`, `ctr_as_local`, `xer_as_local`, `reserved_as_local`, `cr_as_local`, `non_argument_as_local`, `non_volatile_as_local`
- Save/restore helpers in `[main]`: `restgprlr_14_address`, `savegprlr_14_address`, `restfpr_14_address`, `savefpr_14_address`, `restvmx_14_address`, `savevmx_14_address`, `restvmx_64_address`, `savevmx_64_address`, `longjmp_address`, `setjmp_address`
- Arrays in `[main]`: `functions` (`{ address, size }`), `invalid_instructions` (`{ data, size }`)
- Top-level `[[midasm_hook]]`: `name`, `address`, `registers`, `return`, `return_on_true`, `return_on_false`, `jump_address`, `jump_address_on_true`, `jump_address_on_false`, `after_instruction`

---

## 2. Generated Code on arm64 Apple Clang

### 2.1 VMX / VMX128 SIMD
- Inspection of `XenonRecomp/recompiler.cpp` confirms all emitted vector intrinsics use `simde_mm_*` (no raw x86 `_mm_*` intrinsics).
- `third_party/XenonRecomp/thirdparty/simde` is already bundled as a submodule of `XenonRecomp`, so **no separate `sse2neon` or external SIMDe download is required**.
- Vector endianness is handled by reversing the full 16-byte vector (`VectorMaskL`, `VectorMaskR`, `VectorShiftTableL`, `VectorShiftTableR` in `ppc_context.h`).

### 2.2 FPSCR Rounding & Denormals
- `XenonUtils/ppc_context.h` provides an explicit `#elif defined(__aarch64__) || defined(_M_ARM64)` implementation of `PPCFPSCRRegister`:
  - Reads/writes ARM64 `fpcr` via `mrs %0, fpcr` / `msr fpcr, %0`.
  - Rounding modes (`RoundShift = 22`, `RoundMask = 3 << 22`): `GuestToHost` maps PPC `{Nearest, TowardZero, Up (+Inf), Down (-Inf)}` to ARM64 `{0, 3, 1, 2}` (`RN`, `RZ`, `RP`, `RM`).
  - Denormal flushing (`FlushMask = (1 << 19) | (1 << 24)`): sets/clears `FZ16` and `FZ` bits in `fpcr` so VMX operations flush denormals while scalar FPU operations preserve them.
- **Compiler warning check (`-std=c++20 -Wall -Wextra -Wpedantic`):**
  - Compiling a test TU including `ppc_context.h` on Apple Clang 21.0.0 succeeded with **0 errors** and **1 warning** in upstream `ppc_context.h:254`:
    `msr fpcr, %0` passes a `uint32_t csr` operand to `"r"(csr)`, triggering `-Wasm-operand-widths` (recommends `%w0`).
  - **Mitigation:** Include `XenonUtils` and `simde` directories as `SYSTEM` includes (`-isystem`) in our CMake targets so our own code remains strictly `-Wall -Wextra -Wpedantic` warning-clean without patching the submodule.

### 2.3 Timebase & Context Switching
- `ppc_context.h` implements `__rdtsc()` on `arm64` via `mrs %0, cntvct_el0`.
- Kernel timebase (49.875 MHz) can be derived from `mach_absolute_time()` scaled by `mach_timebase_info`.
- `ucontext` (`makecontext`/`swapcontext`) is deprecated on macOS; guest fibers/contexts require an explicit abstraction (marked `TODO` for assembly/Boost.Context/pthread-backed fiber implementation in Phase 3).

---

## 3. Memory, Graphics, & Thermal Feasibility (M4 MacBook Air, 16 GB, Fanless)

- **Memory:** Reserving 4 GB (`mmap(..., PROT_NONE | MAP_NORESERVE)`) consumes no physical RAM. Guest physical/virtual RAM is 512 MB. Host pages on Apple Silicon are **16 KB**, whereas Xbox 360 uses **4 KB / 64 KB** pages; a guest page-state table committing at 16 KB host granularity handles this cleanly.
- **Graphics (D3D-level hooking → Metal):**
  - Direct3D 9 / Xenos command-buffer (`PM4`) emulation is avoided in favor of D3D-level hooking.
  - **Critical-path blocker for M5 (not for scaffolding):** Xenos shader microcode → MSL translation (referencing Xenia's BSD-licensed translator) and EDRAM tiling/resolve handling for >720p scaling.
- **Thermals & Pacing (Unverified Estimate):**
  - Targeting 1080p–1440p at 60 Hz present with 30 Hz guest sim (plus optional MetalFX upscaling and a dynamic resolution scaler targeting a 16.6 ms GPU budget) is *estimated* to fit within a fanless M4's thermal envelope, but this is **unverified** until a playable build (M5–M7) is profiled under sustained load.

---

## 4. Blockers & Risks

| Item | Phase Impacted | Status | Notes |
|---|---|---|---|
| No user XEX/assets in repo | Phase 0 / M2+ | Expected | Scaffolding builds with stub recomp TU (`M1`). |
| `ppc_context.h:254` `-Wasm-operand-widths` | Phase 1+ | Mitigated | Mark upstream include dirs `SYSTEM` in CMake; do not patch submodule. |
| Generated-code size & compile time | M3 | Unknown | Total PPC function count, TU count, and Apple Clang compile times are unknown until the XEX is available. |
| Sustained-load throttling on fanless Air | M5–M7 | Unverified risk | Base M4 MacBook Air is fanless; sustained CPU+Metal GPU load may trigger thermal throttling and affect 16.6 ms budget. |
| Xenos microcode → MSL translator | M5 | Blocker for rendering | Left as `TODO` interface in Phase 4; null backend unblocks M1–M4. |
| Jump-table / function boundary RE | M2–M4 | Needs user XEX | `XenonAnalyse` + manual TOML overrides. |
| 60 FPS sim stability (MotionScan, audio sync, physics) | M7–M8 | Needs runtime RE | Default is 30 Hz sim / 60 Hz present; per-hook toggles prepared. |

## Pinned upstream

XenonRecomp: `ddd128bcca99fe8bfbb99bea583c972351fa6ace` (hedge-dev/XenonRecomp, main)
