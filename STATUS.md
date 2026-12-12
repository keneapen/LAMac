# L.A. Noire (Xbox 360) Static Recompilation — Status

## Current Milestone & Phase Status
- **Phase 1 (Build & Toolchain):** Complete on macOS `arm64` (`AppleClang`, CMake presets `macos-arm64-debug` and `macos-arm64-release`, `-Wall -Wextra -Wpedantic` with `-Werror` support, `XenonRecomp` included as `-isystem`).
- **Phase 2 (Guest Memory & PPC Context Check):** Complete. `GuestMemory` reserves a 4 GB host virtual address space, translates guest big-endian loads/stores, maps 4 KB guest pages over 16 KB host pages on Apple Silicon without `PROT_EXEC` on host anonymous memory, and passes `lanoire_guest_memory_tests`.
- **Phase 3A (Core Runtime Foundation):** Complete. Added 49.875 MHz `TimebaseClock` (`src/kernel/timebase.*`), AAPCS64 guard-paged `Fiber` context switcher (`src/kernel/fiber.*`, `src/kernel/fiber_arm64.S`), and `FunctionLookupTable` (`src/kernel/func_table.*`) in the 4 GB reservation outside the 512 MB physical RAM budget, verified by `lanoire_phase3_core_tests`.
- **Phase 3B (Kernel Sync, Allocator & VFS Shims):** Complete. Added `KernelEvent`, `KernelSemaphore`, `KernelCriticalSection` (`src/kernel/kernel_sync.*`), `GuestVirtualAllocator` (`src/kernel/kernel_mem.*`), and `VirtualFileSystem` (`src/kernel/vfs.*`), verified by `lanoire_phase3_shims_tests`.
- **Phase 4 (Graphics, Audio & Input Scaffolding):** Complete. Added `NullRenderBackend` (`src/graphics/render_backend.*`), `NullAudioSink` (`src/audio/audio_engine.*`), and `InputManager` (`src/input/controller_state.*`), verified by `lanoire_phase4_media_input_tests`.
- **Phase 5 (XEX/STFS Metadata & Multi-Disc VFS):** Complete. Added big-endian `XEX2` and STFS (`CON `, `LIVE`, `PIRS`) header inspection (`inspect_container_bytes`, `inspect_container_file`) and `mount_multi_disc_layout()` (`src/loader/xex_stfs_meta.*`), verified by `lanoire_phase5_loader_meta_tests`.
- **Headless Runtime Loop:** Complete. Wired `HeadlessRuntime` (`src/game/runtime_loop.*`) into `src/game/main.cpp` with configurable `game_data_dir` / `save_data_dir` and automatic `disc1..disc3` discovery and mounting (aliasing `disc1` to `game:\` when present), verified by `lanoire_runtime_loop_tests`.

## Test Suites (7 / 7 Passing)
1. `lanoire_stub_tests`
2. `lanoire_guest_memory_tests`
3. `lanoire_phase3_core_tests`
4. `lanoire_phase3_shims_tests`
5. `lanoire_phase4_media_input_tests`
6. `lanoire_runtime_loop_tests`
7. `lanoire_phase5_loader_meta_tests`

## Next Up
- Full XEX2 / STFS section and execution-info parsing and PowerPC static recompilation integration once retail image dumps are placed in `game_data/`.

## XEX2 Optional Headers & HeadlessRuntime Surface
- `src/loader/xex_stfs_meta.*` parses XEX2 optional header entries (`header_id`, low-byte length/offset rules, and bounds-checked payload extraction) alongside XEX2 and STFS (`CON`/`LIVE`/`PIRS`) header inspection.
- `HeadlessRuntime::init()` inspects `game_data/default.xex` (falling back to `game_data/disc1/default.xex` when present) and exposes `default_xex_metadata()` as well as `xex2_detected`, `xex2_optional_header_count`, and `xex2_optional_header_ids` on `RuntimeSummary`.

## XEX2 Metadata & Passing Test Suite
- `HeadlessRuntime` inspects `game_data/default.xex` (falling back to `game_data/disc1/default.xex`) and reports `xex2_detected`, `xex2_optional_header_count`, and `xex2_optional_header_ids` on `RuntimeSummary`.
- `src/game/main.cpp` prints `xex2` and `xex2_opt_headers` alongside frame, audio, and timebase summary fields.
- All 7 CTest suites pass under both `macos-arm64-debug` and `macos-arm64-release`.
