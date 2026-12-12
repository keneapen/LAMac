# Project Status — L.A. Noire Static Recompilation (macOS arm64)

- **Current Milestone:** Phase 1 / M1 (Scaffolding & Stub Recomp TU)
- **Completed Phases:** Phase 0 (pinned `XenonRecomp` at `ddd128bcca99fe8bfbb99bea583c972351fa6ace`, feasibility & title notes)
- **Open Issues:**
  - No user-supplied `.xex`, `.xexp`, or disc dump in workspace (`game_data/` ignored).
  - Upstream `ppc_context.h:254` emits `-Wasm-operand-widths` on `msr fpcr, %0`; mitigated via `SYSTEM` include paths in CMake without patching the submodule.
  - Real XEX function table, entry point, kernel imports, and Xenos-to-MSL shader translation are pending later milestones (M2–M5).
- **Next Step:** Review Phase 1 build and `ctest` output; commit Phase 1 upon confirmation before starting Phase 2.
