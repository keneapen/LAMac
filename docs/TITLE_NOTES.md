# Title Notes — L.A. Noire (Xbox 360)

> [!IMPORTANT]
> **No `.xex` or game files are present in this workspace.**
> All binary-specific fields below are marked `UNKNOWN` until the user inspects their own legally obtained dump. Items listed under *Initial Hypotheses* are unverified starting assumptions provided in the project brief and must be verified against the actual XEX before relying on them.

---

## 1. Verified Binary Metadata (from User XEX)

| Field | Value | Source / Verification Method |
|---|---|---|
| Title ID | `UNKNOWN` | Read `XEX_HEADER_EXECUTION_INFO` (`0x00040006`) from patched XEX via `tools/inspect_xex.py`. Never hardcode. |
| Media ID / Disc Count | `UNKNOWN` | Read `XEX_HEADER_MULTIDISC_MEDIA_IDS` (`0x000406FF`) and `Xex2SecurityInfo::xgd2MediaId`. |
| Image Base / Size | `UNKNOWN` | Read `XEX_HEADER_IMAGE_BASE_ADDRESS` (`0x00010201`) & `Xex2SecurityInfo::imageSize`. |
| Entry Point | `UNKNOWN` | Read `XEX_HEADER_ENTRY_POINT` (`0x00010100`). |
| Original PE Name | `UNKNOWN` | Read `XEX_HEADER_ORIGINAL_PE_NAME` (`0x000183FF`). |
| Module List | `UNKNOWN` | Inspect XEX sections and disc filesystem. |
| Kernel Import List | `UNKNOWN` | Parse `XEX_HEADER_IMPORT_LIBRARIES` (`0x000103FF`) via `tools/inspect_xex.py` to prioritize kernel shims. |
| Video Codec | `UNKNOWN` | Inspect disc media assets (e.g., Bink `.bik` vs WMV/VC-1) and XEX static/import libraries. |
| Title Update (TU) Required | `UNKNOWN` | Verify whether base `default.xex` requires `.xexp` TU patch before analysis/recompilation. |

---

## 2. Initial Hypotheses (Unverified — Verify Against Binary)

- **Title ID:** Believed to be `5454082B` (Rockstar / Team Bondi, 2011).
- **Disc Layout:** Believed to have shipped on **3 discs**. Runtime VFS must support multiple disc roots and a disc-swap hook.
- **Title Update (TU):** Believed to have a Title Update (`.xexp`) that patches `default.xex`.
  - **Encryption & Compression (`XenonUtils/xex.cpp`):** Verified from `Xex2LoadImage` in `third_party/XenonRecomp/XenonUtils/xex.cpp` that upstream handles `XEX_ENCRYPTION_NORMAL` (retail AES key via `tiny-AES-c`) and `XEX_COMPRESSION_BASIC` / `XEX_COMPRESSION_NORMAL` (LZX via `libmspack`) natively. **Pre-decryption and pre-decompression are not required** for retail XEX2 files.
  - **Patching Workflow:** Always apply the `.xexp` TU **before** running `XenonAnalyse` or `XenonRecomp`.
  - **Tooling:**
    1. Built-in `XenonRecomp` / `XenonUtils` `XexPatcher` (configured via `patch_file_path` and `patched_file_path` in the `XenonRecomp` TOML, or invoked via `tools/apply_title_update.sh`).
    2. External `xextool` (optional, only if manual inspection is desired).
- **Native Target:** Believed to target **30 FPS** at approximately **720p**.
  - Default runtime plan: **30 Hz guest simulation** with **60 Hz host presentation** (optional interpolation later). True 60 Hz sim is a late, optional experiment (`M8`).
- **Audio:** XMA audio streams decoded via `libavcodec` (FFmpeg) behind an audio decoder interface.
- **Saves / DLC / Online:**
  - Expect XContent / STFS save packages and DLC content roots.
  - Expect Xbox Live / Rockstar Social Club calls — stub online calls, log them, and return failure.
- **Streaming:** Heavy asset streaming expected; async/overlapped file I/O with completion events must be accurate.

---

## 3. Suspected 60 FPS Risk Areas (Investigate, Do Not Assume)

Each area below will receive a toggleable hook with a `TODO` placeholder (disabled while binary addresses are unset):

1. **Facial Animation Playback (MotionScan):** May be authored/timed at 30 FPS or tied to audio frame counts.
2. **Audio / Cutscene Sync:** Lip-sync and dialogue timing may drift if sim rate diverges from audio clock.
3. **Physics Steps:** Fixed vs variable `dt` assumptions in vehicle/character physics.
4. **VSync-Tied Timers:** Frame-counter-based timers assuming 33.33 ms ticks.
5. **Asset Streaming:** Streaming budget/queue cadence tied to frame intervals.

---

## 4. How to Populate This File Once You Have Your Dump

1. Extract your legally obtained Xbox 360 discs (Disc 1–3) and any Title Update (`.xexp`) into a local directory outside git tracking (e.g. `game_data/`).
2. Apply any Title Update (`.xexp`) to `default.xex` using `tools/apply_title_update.sh` (or `XenonRecomp`'s `patch_file_path` / `patched_file_path`) to produce a TU-patched `.xex`. (Retail encryption and LZX compression are handled natively by `XenonUtils`.)
3. Run `python3 tools/inspect_xex.py <path/to/default_patched.xex>` (available in Phase 7) to extract:
   - Exact Title ID, Image Base, Entry Point, and Section table.
   - Full Kernel Import Library list and ordinals (determines Phase 3 shim priority).
4. Inspect the extracted disc media folders to identify the exact video container/codec (`*.bik`, `*.wmv`, etc.) and disc layout.
5. Update Section 1 above with the verified values, replacing `UNKNOWN`.
