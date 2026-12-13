# Star Fox 64 (Recompiled Native ARM64 Port — Starfox64Recomp)

- **Slug:** `starfox64`
- **Title:** `Star Fox 64`
- **Year / Platform:** `1997 / Nintendo 64 (MIPS R4300i -> Native AArch64 Static Recompilation)`
- **RomM Platform:** `n64`
- **RomM ID:** `0`
- **Status:** `Ready for testing` (Unverified on Duo Lite)
- **Runtime Pin:** `sonicdcer/Starfox64Recomp @ 1.0.3` (`Starfox64Recompiled-v1.0.3-Linux-ARM64-Release.zip`)
- **Graphics Backend:** `RT64 (Vulkan 1.3 — Adreno 610 Mesa 26.3.1-lto Turnip, native Wayland)`
- **Save Paths:** `~/.config/Starfox64Recompiled/saves`

## Official Upstream Release Pin (Linux ARM64)

- `runtime_archive: Starfox64Recompiled-v1.0.3-Linux-ARM64-Release.zip`
- `runtime_archive_sha256: 85408daa5ceac1fc208a744b0a35fb316c417d62c709761aceb242353fb2a1c0`
- `runtime_archive_bytes: 14074262`
- `required_rom: User-supplied Star Fox 64 (USA) (Rev 1) .z64 ROM (NOT included in repo)`

## DuoLinux Runtime & Adreno 610 Notes (Pre-Test Checklist)

- **Status:** Official upstream Linux-ARM64 release pinned and tracked via `scripts/watch_upstream.sh`; **not yet live-benchmarked on Retroid Pocket Duo Lite (`SM6125` / Adreno 610)**.
- **Renderer (`RT64` / Turnip Vulkan):** Requires `TU_DEBUG=noconform` (and verify whether RT64 needs `sysmem` vs GMEM on Adreno 610, plus `MESA_VK_ENABLE_SUBMIT_THREAD=true` vs `false`). Target `DSI-1` native Wayland (`SDL_VIDEODRIVER=wayland`) at `60 FPS` with `libduo_sched.so` v2 BIG A73 `4–7` isolation.
- **No Copyrighted Assets:** Zero ROMs, extracted game assets, or runtime binaries are tracked in git (`ports/.gitignore`). Users must supply their own legally dumped USA Rev 1 `.z64` ROM locally on-device.

## Controls (SDL2 GameController)

- **Left Stick:** Arwing / Landmaster / Blue-Marine Flight & Aiming
- **A (South) / R2 (RT):** Laser / Charge Shot
- **B (East):** Smart Bomb
- **X (West) / Y (North):** Boost / Brake
- **L1 (LB) / R1 (RB):** Bank Left / Bank Right (Double-tap Barrel Roll)
- **D-Pad / C-Buttons:** Camera View & Somersault / U-Turn
- **Start:** Pause Menu
