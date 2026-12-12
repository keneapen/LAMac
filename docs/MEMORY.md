# Guest Memory Architecture — L.A. Noire (macOS arm64)

## Address Space & Page Granularity
- **Guest virtual address space:** 4 GB (`0x00000000`–`0xFFFFFFFF`), reserved up front via `mmap(..., PROT_NONE | MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0)`. Reserving virtual address space consumes no physical RAM until pages are committed.
- **Guest physical RAM budget:** 512 MB (`0x20000000` bytes) on Xbox 360.
- **Guest vs. Host page sizes:** Xbox 360 uses 4 KB (and 64 KB) pages, whereas Apple Silicon (`arm64` macOS) uses **16 KB** host pages. `GuestMemory` tracks state per **4 KB** guest page in `pages_`, while applying host `mmap` / `mprotect` operations aligned to `host_page_size_` (queried at runtime via `sysconf(_SC_PAGESIZE)`).
- **4 KB page alignment on commit/decommit:** At entry, `commit()` and `decommit()` align `[guest_addr, guest_addr + size)` outward to 4 KB guest-page boundaries (`align_down` start, `align_up` end) so page-table state updates and zero-fills apply to whole 4 KB guest pages.

## Protection Model & SIGBUS Explanation
- **Guest protection tracking:** Each 4 KB entry in `pages_` records `reserved`, `committed`, and the guest-requested `protection` (`None`, `Read`, `ReadWrite`, `ReadExecute`). `page_state()` returns the guest-requested protection for that 4 KB page.
- **Host protection mapping:** Each 16 KB host page receives the most permissive protection among its committed 4 KB subpages (`ReadWrite` > `Read`/`ReadExecute` > `None`).
  - `PageProtection::ReadExecute` maps to `PROT_READ` on the host—never `PROT_EXEC`. Recompiled code runs natively on arm64, guest memory is never executed on the host, and `PROT_EXEC` on anonymous memory is a hazard on macOS arm64.
- **Decommit & SIGBUS prevention:** When `decommit()` clears a 4 KB subpage inside a 16 KB host page that still has another committed 4 KB subpage, it cannot unmap the shared 16 KB host page (`PROT_NONE`). Instead, it zero-fills the decommitted 4 KB-aligned guest range. If the remaining committed subpage only requested `Read` (`PROT_READ`), writing zeros directly would raise `SIGBUS` (`EXC_BAD_ACCESS` code 2). To avoid that `SIGBUS`, `decommit()` temporarily elevates the host page to `PROT_READ | PROT_WRITE` for the zero-fill (`std::memset`) and then restores `mprotect` to the protection required by the remaining committed subpage(s).
- **Rejecting `PageProtection::None` in `commit()`:** `commit()` rejects `PageProtection::None` (returning `false`) so committed pages always have an active access mode and deallocation goes through `decommit()`.

## Bounds & Accessor Policy
- `translate()` and `translate_range()` are unchecked, fast pointer offsets (`base_ + guest_addr`) with identical behavior in Debug and Release.
- `try_translate_range()` bounds-checks against `[0, kGuestAddressSpaceSize)` and returns `nullptr` on out-of-range inputs.
- Typed `load_*` and `store_*` accessors check only that `[guest_addr, guest_addr + sizeof(T))` lies within the 4 GB reservation (via `try_translate_range`)—they do **not** check whether the target page is committed—and abort (`std::abort()`) with a diagnostic message on out-of-range access in both Debug and Release.

## TODOs (M2/M3 & Phase 3)
- **Physical heap virtual mirrors (M2/M3):** Map Xbox 360 virtual address regions and physical heap virtual mirrors once verified against Xenia's memory map and the L.A. Noire XEX.
- **Phase 3 function lookup table (`PPC_LOOKUP_FUNC`):** Recompiled code uses `PPC_LOOKUP_FUNC` at `base + PPC_IMAGE_BASE + PPC_IMAGE_SIZE + (addr - PPC_CODE_BASE) * 2`, placing a function-pointer table in host memory inside the 4 GB reservation right after the image. Because this lookup table resides in host memory inside the 4 GB reservation rather than guest RAM, it is not part of the 512 MB guest physical RAM budget.
