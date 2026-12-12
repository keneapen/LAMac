# Project Status: L.A. Noire Static Recompilation (macOS arm64)

- **Current milestone:** M1 (builds with no game present), verified on arm64 Debug and Release with -Werror
- **Completed:** Phase 0 (XenonRecomp pinned at ddd128bcca99fe8bfbb99bea583c972351fa6ace, feasibility and title notes), Phase 1 (skeleton, presets, stub recomp TU, ctest)
- **Layout:** src/{recomp,kernel,graphics,audio,input,game}, tools/, tests/, docs/. kernel, graphics, audio, input and tools are empty placeholders until Phases 3-7.
- **Open issues:**
  - No user .xex/.xexp in workspace (game_data/ is gitignored).
  - The SYSTEM-include mitigation for ppc_context.h:254 (-Wasm-operand-widths) is not yet exercised. First real check is when Phase 2 includes ppc_context.h.
  - Xenos microcode to MSL translation, jump tables, and 60 FPS hooks need the XEX (M2+).
- **Next step:** Phase 2 (guest memory), pending confirmation.
