# Banjo-Kazooie (Recompiled Native ARM64 Port — BanjoRecomp)

- **Slug:** `banjo`
- **Title:** `Banjo-Kazooie`
- **Year / Platform:** `1998 / Nintendo 64 (MIPS R4300i -> Native AArch64 Static Recompilation)`
- **RomM Platform:** `n64`
- **RomM ID:** `0`
- **Status:** `Ready for testing` (Unverified on Duo Lite)
- **Runtime Pin:** `BanjoRecomp/BanjoRecomp @ v1.0.2` (`BanjoRecompiled-v1.0.2-Linux-ARM64.tar.gz`)
- **Graphics Backend:** `RT64 (Vulkan 1.3 — Adreno 610 Mesa 26.3.1-lto Turnip, native Wayland)`
- **Save Paths:** `~/.config/BanjoRecompiled/saves`

## Official Upstream Release Pin (Linux ARM64)

- `runtime_archive: BanjoRecompiled-v1.0.2-Linux-ARM64.tar.gz`
- `runtime_archive_sha256: 53515be8bc453bc32ed8cbc72e3cd06350ab4a28bd94b0aa6499d4b963a83757`
- `runtime_archive_bytes: 8414426`
- `required_rom: User-supplied Banjo-Kazooie (USA) (v1.0) .z64 ROM (NOT included in repo)`

## DuoLinux Runtime & Adreno 610 Notes (Pre-Test Checklist)

- **Status:** Official upstream Linux-ARM64 release pinned and tracked via `scripts/watch_upstream.sh`; **not yet live-benchmarked on Retroid Pocket Duo Lite (`SM6125` / Adreno 610)**.
- **Renderer (`RT64` / Turnip Vulkan):** Requires `TU_DEBUG=noconform` (and verify Adreno 610 Vulkan feature/extension requirements for RT64 + MSAA/internal resolution scaling). Target `DSI-1` native Wayland (`SDL_VIDEODRIVER=wayland`) with `libduo_sched.so` v2 BIG A73 `4–7` isolation.
- **No Copyrighted Assets:** Zero ROMs, extracted game assets, or runtime binaries are tracked in git (`ports/.gitignore`). Users must supply their own legally dumped USA v1.0 `.z64` ROM locally on-device.

## Controls (SDL2 GameController)

- **Left Stick:** Movement
- **Right Stick:** Dual-Analog Camera (Native RT64 / Recomp enhancement)
- **A (South):** Jump / Flap Flip
- **B (East):** Attack / Roll / Beak Barge
- **L2 (LT) / Z:** Crouch (Talon Trot / Wonderwing / Egg Firing modifiers)
- **R1 (RB):** Center Camera
- **Start:** Pause Menu
