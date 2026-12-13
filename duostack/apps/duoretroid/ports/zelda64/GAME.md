# The Legend of Zelda: Majora's Mask (Recompiled Native ARM64 Port — Zelda64Recomp)

- **Slug:** `zelda64`
- **Title:** `The Legend of Zelda: Majora's Mask`
- **Year / Platform:** `2000 / Nintendo 64 (MIPS R4300i -> Native AArch64 Static Recompilation)`
- **RomM Platform:** `n64`
- **RomM ID:** `0`
- **Status:** `Ready for testing` (Unverified on Duo Lite)
- **Runtime Pin:** `Zelda64Recomp/Zelda64Recomp @ v1.2.2` (`Zelda64Recompiled-v1.2.2-Linux-ARM64.zip`)
- **Graphics Backend:** `RT64 (Vulkan 1.3 — Adreno 610 Mesa 26.3.1-lto Turnip, native Wayland)`
- **Save Paths:** `~/.config/Zelda64Recompiled/saves`

## Official Upstream Release Pin (Linux ARM64)

- `runtime_archive: Zelda64Recompiled-v1.2.2-Linux-ARM64.zip`
- `runtime_archive_sha256: 2e49b96aced578363065e1764ca96eaa5590cb6f7e80efd10e8ce1a08462b933`
- `runtime_archive_bytes: 19228944`
- `required_rom: User-supplied Legend of Zelda: Majora's Mask (USA) .z64 ROM (NOT included in repo)`

## DuoLinux Runtime & Adreno 610 Notes (Pre-Test Checklist)

- **Status:** Official upstream Linux-ARM64 release pinned and tracked via `scripts/watch_upstream.sh`; **not yet live-benchmarked on Retroid Pocket Duo Lite (`SM6125` / Adreno 610)**.
- **Renderer (`RT64` / Turnip Vulkan):** Requires `TU_DEBUG=noconform` (verify Adreno 610 RT64 framebuffer effects — e.g. Lens of Truth / Picto Box / pause-screen blur — plus 60 FPS interpolation headroom on SM6125). Target `DSI-1` native Wayland (`SDL_VIDEODRIVER=wayland`) with `libduo_sched.so` v2 BIG A73 `4–7` isolation.
- **No Copyrighted Assets:** Zero ROMs, extracted game assets, or runtime binaries are tracked in git (`ports/.gitignore`). Users must supply their own legally dumped USA `.z64` ROM locally on-device.

## Controls (SDL2 GameController)

- **Left Stick:** Movement
- **Right Stick:** Dual-Analog Free Camera (Native RT64 / Recomp enhancement)
- **A (South):** Action / Roll / Talk
- **B (East):** Sword / Cancel
- **X (West) / Y (North) / R1 (RB):** C-Left / C-Down / C-Right Items & Masks
- **L2 (LT) / Z:** Z-Target | **R2 (RT):** Shield
- **Start:** Pause / Inventory Subscreens
