# Feasibility & Architecture Notes (macOS arm64)

## Timing & Execution Model
- **Kernel Timebase:** 49.875 MHz (`49,875,000` ticks/sec), implemented in `TimebaseClock` using `mach_absolute_time()` and `mach_timebase_info`.
- **Pacing Targets:** 30 Hz guest simulation baseline and 60 Hz frame presentation baseline (`ticks_for_hz(60)`).
- **Guest Fibers on arm64:** Uses an explicit AAPCS64 assembly switch (`_lanoire_fiber_switch_arm64`) saving `x19`–`x30`, `sp`, and `d8`–`d15` on guard-paged stacks rather than deprecated `ucontext`.

## Container Metadata & Multi-Disc Layout
- **XEX2 & STFS Header Inspection (`src/loader/xex_stfs_meta.*`):** Parses big-endian `XEX2` (`0x58455832`) header/image sizes and STFS (`CON `, `LIVE`, `PIRS`) magic headers from buffers or disk files without requiring full retail dumps.
- **Multi-Disc Auto-Mounting:** `mount_multi_disc_layout()` registers `disc1..discN` roots in `VirtualFileSystem` (optionally aliasing `disc_number == 1` to `game:\`), and `HeadlessRuntime::init()` automatically scans `<game_data_dir>/disc1` through `<game_data_dir>/disc3` when present.

## Subsystems Wired
- **Kernel & Memory (`src/kernel/`):** `GuestMemory`, `FunctionLookupTable` (`PPC_LOOKUP_FUNC` region after image inside the 4 GB reservation), `KernelEvent`, `KernelSemaphore`, `KernelCriticalSection`, `GuestVirtualAllocator`, and `VirtualFileSystem`.
- **Loader (`src/loader/`):** `inspect_container_bytes`, `inspect_container_file`, and `mount_multi_disc_layout`.
- **Media & Input (`src/graphics/`, `src/audio/`, `src/input/`):** `NullRenderBackend`, `NullAudioSink`, and 4-port `InputManager`.
- **Headless Runtime (`src/game/runtime_loop.*`, `src/game/main.cpp`):** Initializes memory, renderer, audio sink, controller port 0, VFS roots (`game:\`, `save:\`), discovered `disc1..disc3` mounts, and runs bounded deterministic frames tested under `ctest`.
