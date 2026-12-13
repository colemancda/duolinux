# Upstream OSS Wave 3 & Batch A Integration — Live Hardware Verification Matrix

- **Target Hardware:** Retroid Pocket Duo Lite (`Qualcomm SM6125`: 4× Cortex-A73 `4–7` @ `2016 MHz` + 4× Cortex-A53 `0–3` @ `1804 MHz`, Adreno 610 @ `950 MHz` — measured `vkpeak` `60.51 GFLOPS` FP32 / `115.47 GFLOPS` FP16, `5.3 GiB` non-coherent LPDDR4X UMA, `DSI-1` `1080×1920@59.812 Hz` + `DP-1` `1280×960@59.812 Hz` 8 bpc)
- **Date:** `2026-12-12`
- **Scope:** Wave 3 & Batch A live hardware integration building directly on [Wave 1 (`5d56834`)](upstream_oss_wave1_integration_matrix.md) and [Wave 2 (`35b957f`)](upstream_oss_wave2_integration_matrix.md): **Hardware 9-axis `QMI8658` + `QMC6308` IMU unlock over `7.3.8` ADSP FastRPC + `hexagonrpcd`**, **`InputPlumber v0.86.0`** (`0005` `/sys` devpath fix, strict `0`-error + `0.00 ctx/s` gate), **`Azahar 219d743 + 07` cached-RAM WC staging backport**, **scoped `/opt/ffmpeg-venus/lib-codec` `1080p60` DRM-PRIME wiring (`duo-venus-env`)**, **dynamic `RetroArch v1.22.2` RomM `5.4.1` WebDAV Cloud Sync in `DuoRetroid`**, **official Linux-ARM64 N64 Recomp port sheets**, **ALSA/UCM2 3.5 mm headset jack audit**, **~2.1 GiB microSD disk reclaim**, and **patched `Wine 12.0-rc2` (`01..04-*-wine12.patch`) A/B audit & honest hold**.
- **Safety & Quality Invariants:** Every promoted component verified live on `10.55.0.1` with **`0` GPU/SMMU/ADSP faults**, **`0` PipeWire audio xruns**, direct Wayland **Visual QA**, **`duo-health-check.sh PASS=23 WARN=0 FAIL=0`**, **`verify-global-persistence.sh PASS=52 FAIL=0`**, **`duosteam-selftest 12/12 PASS`**, **`duoretroid-selftest PASS`**, and **`7.2.11-nf-va48-a73-p3`** rollback preserved intact.

---

## 1. Executive Keep vs. Hold Engineering Verdicts

| Pillar | Component | Baseline (`35b957f`) | Wave 3 / Batch A Tested | Final Verdict | Tracked Landings & Headline Hardware Impact |
|---|---|---|---|---|---|
| **W3-1** | **Hardware 9-Axis IMU (`QMI8658` + `QMC6308`)** | Physical `QMI8658` identified; `sns_registry` awaiting FastRPC | `7.3.8` FastRPC DT `0123` (`compute-cb@3` `0x43`/`0x44`) + `hexagonrpcd` `0001` persist patch + `duo-hexagonfs-prepare.sh` + `libssc` + `duo-imu-bridge` | **🏆 UNLOCKED & KEEP ACTIVE** *(bridge opt-in)* | [`kernel/patches/7.3.8/0123-*.patch`](../../kernel/patches/7.3.8/0123-arm64-dts-qcom-sm6125-enable-adsp-fastrpc-and-compute-cb.patch), [`patches/hexagonrpcd/0001-*.patch`](../../patches/hexagonrpcd/0001-rpcd_builder-map-SM6125-QMI8658-persist-sensor-files.patch), [`toolkit/imu/`](../../toolkit/imu/) — **LIVE 9-axis hardware unlocked:** `QMI8658` accel (`Z = +9.67 m/s²`, `20.0 Hz`), `QMI8658` gyro (`20.0 Hz`), bonus `QMC6308` magnetometer (`~10.0 Hz`, `25.5, -89.1, -78.0 μT`). `hexagonrpcd` idle: **`0.00 ctx/s` / `0.00% CPU`** (`480 KiB` RSS), `0` SMMU/ADSP faults, `0` InputPlumber conflict. |
| **W3-2** | **`InputPlumber v0.86.0`** | `v0.85.0` (`0001..0004`, `0.00 ctx/s`) | `v0.86.0` + `0001..0005` (`0005-hide-fallback-missing-parent.patch` w/ `/sys` devpath fix) | **🏆 PROMOTE `v0.86.0`** | [`patches/inputplumber/0001..0005-*.patch`](../../patches/inputplumber/), [`toolkit/cross/build-inputplumber.sh`](../../toolkit/cross/build-inputplumber.sh) — **`0` `ERROR` lines** across cold start, restart recovery, AND real full-system cold boot (`COLD_BOOT_IP_ERRORS=0`); settled 10 s idle across all 8 threads: **`vol=0 nonvol=0 ticks=0` (`0.00 ctx/s`, `0.00% CPU`)**. |
| **W3-3** | **`Azahar 219d743 + 07` WC Staging** | `219d743` (`01..06`, stable Wave 1 base) | `219d743` + `01..06` + backported `07` cached-RAM WC staging & `HostCached` Download buffer (`DUO_AZAHAR_CACHED_STAGING=1`) | **🏆 PROMOTE `AZ-1` (`219d743 + 07`)** | [`toolkit/gaming/patches/07-azahar-cached-ram-wc-staging-audit.patch`](../../toolkit/gaming/patches/07-azahar-cached-ram-wc-staging-audit.patch) — **ZERO `1.04 s` freeze** + 100% Wave 1 `.cst` savestate parity; ***Bravely Default* `2×` HD Max Perf: `+29.0%` 1%L (`24.80 → 31.99`), `-12.38 ms` p99 (`34.05 → 21.67`), `-61.0%` SD (`8.12 → 3.17 ms`)**; ***RE: Revelations*: `-13.5 to -16.5 ms` lower max frame spike** across `1×`/`2×` + `+4.7%` 1%L at `2×`; `0.01–0.02%` KWin GPU. |
| **W3-4** | **Patched `Wine 12.0-rc2` (`01..04`)** | `Wine 11.16 (Hangover)` (`/usr/bin/wine`) | `Wine 12.0-rc2` + ALL 4 DuoLinux patches (`01..04-*-wine12.patch`, `-O3 -mcpu=cortex-a73`) | **❌ HOLD UNTIL `12.0` STABLE · KEEP `11.16` DEFAULT** | [`patches/wine/01..04-*-wine12.patch`](../../patches/wine/), [`toolkit/cross/build-wine-arm64ec.sh`](../../toolkit/cross/build-wine-arm64ec.sh) — All 4 patches worked (`DSI-1` upright, zero-config FEX/Box64 + `/dev/ntsync`, `+0.46%` 3DMark Gfx / `+3.95%` cold Physics / `+8.1%` `duobench_cpu_x64`), **but *FFVI Pixel Remaster* hit a 4/4 `UnityPlayer.dll+0x13F2200` (`c0000005` NULL-write) crash**. Reclaimed `1.1 GiB` `/opt/wine-12.0` from microSD; patches preserved for `12.0` stable. |
| **A1** | **`FFmpeg Venus` `libmpv` Wiring** | `/opt/ffmpeg-venus` unwired; stock `v4l2m2m-copy` choked HEVC/VP9 `1080p60` | Scoped `/opt/ffmpeg-venus/lib-codec` (`libavcodec.so.61` only) + `duo-venus-env` + `hwdec=v4l2m2m,v4l2m2m-copy` | **🏆 PROMOTE ACTIVE** | [`overlay/usr/local/bin/duo-venus-env`](../../overlay/usr/local/bin/duo-venus-env), [`overlay/etc/mpv/mpv.conf`](../../overlay/etc/mpv/mpv.conf), `duofin.desktop`, `duotube.desktop` — **`60.0 FPS`, `0/0` drops, `28.8–30.2%` CPU** across H.264, HEVC, AND VP9 `1080p60` on Wayland (`-78.6% to -85.8%` vs SW), retaining `has_https=True` (all 75 Debian `libavformat` protocols + `gnutls`), `0` Venus/SMMU faults. |
| **A2** | **`RetroArch v1.22.2` RomM WebDAV** | `RetroArch v1.22.2` compiled w/ WebDAV; unwired in `DuoRetroid` | Live RomM `5.4.1` `/api/sync/retroarch/` E2E + dynamic zero-secret `RetroArchWebdavConfig` in `DuoRetroid` (`0600` `romm_auth.json`) | **🏆 PROMOTE ACTIVE** | [`duostack/apps/duoretroid/`](../../duostack/apps/duoretroid/README.md) — Read-only E2E downloaded `4/4` real state files in **`0.856 s`** (`0` errors); opt-in `"RetroArch Native WebDAV"` toggle & `0600` Basic Auth password storage in RomM Settings; `DUORETROID_SELFTEST_PASS`. |
| **A3** | **Official ARM64 N64 Recomp Sheets** | Only `nfsu2` tracked under `ports/` | Official Linux-ARM64 release manifests (`StarFox64Recomp 1.0.3`, `BanjoRecomp v1.0.2`, `Zelda64Recomp v1.2.2`) | **✅ LANDED** *(unverified on device)* | [`duostack/apps/duoretroid/ports/`](../../duostack/apps/duoretroid/ports/) — SHA-256 verified upstream locks, zero copyrighted ROMs/assets, `watch_upstream.sh` `4/4 [UP_TO_DATE]`. |
| **A4** | **MicroSD Space Reclaim (`10.55.0.1`)** | `12G` free (`84%` used) | Pruned 7 dead kernel module trees, obsolete `.bak-*` dirs, & `/opt/wine-12.0` (`1.1 GiB`) | **🏆 `~2.1 GiB` RECLAIMED (`14G` FREE)** | Rootfs dropped `84% → 81%` (`12G → 14G` free, `13,896,656 KiB` avail) while preserving `7.2.11-nf-va48-a73-p3` rollback, `p88` `.bak-*`, `steam-real-prefix`, `session.vault`, and user ROMs/saves 100% intact. |
| **A5** | **3.5 mm Headset Jack Audit (`7.3.8`)** | Untested on `7.3.8` | Full SoundWire (`wcd937x`), ALSA jack controls, UCM2 (`25/25` controls), & PipeWire route audit | **✅ `25/25` VERIFIED** *(physical plug awaits manual test)* | `wcd937x` RX/TX SoundWire slaves `Attached`, `a470000.soundwire` `power/control=on`, `/dev/input/event8` jack registered, `25/25` UCM2 mixer controls & all 4 PipeWire `HiFi` profiles verified (`0` errors). |

---

## 2. Pillar W3-1 — Hardware 9-Axis IMU Unlock (`QMI8658` + `QMC6308` over ADSP FastRPC)

### 2.1 Authoritative SM6125 Hardware Path Proof (Why Path A ADSP FastRPC Won & Path B AP I2C Was Disqualified)
Ground-truth audit of stock Android DTBs, live `/lib/firmware/qcom/sm6125/adsp.mbn`, `persist`, and `vdlkm` proved:
1. **Path B (AP Linux `I2C-9`) Disqualified:** `i2c@4c90000` (`qupv3_se9`) is WCN3990 Bluetooth 4-wire UART (`uart9`), NOT an IMU bus. In Qualcomm SEE (`sns_com_port_i2c.c`) on SM6125, `bus_instance = 9` maps to **`QUPV3_1_SE2` (`0x04c88000`, `i2c7`, `gpio28/29`)**, which is locked to `AC_VM_ADSP` by TrustZone `QUPV3_1_XPU3` with ADSP-managed NPA power rails (`/pmic/client/sensor_vddio` & `/see/rail/eLDO`).
2. **Path A (ADSP/SSC FastRPC + `hexagonrpcd` + `libssc` + `duo-imu-bridge`) Authoritative Winner:** Live `7.3.8-nf-va48-a73` already had `CONFIG_QCOM_FASTRPC=y` built-in and ADSP already announced `fastrpcglink-apps-dsp`. Adding the verified SM6125 `fastrpc` + `compute-cb@3` node (`iommus = <&apps_smmu 0x0043 0x0>, <&apps_smmu 0x0044 0x0>`, `qcom,nsessions = <5>`, `qcom,non-secure-domain`) in [`kernel/patches/7.3.8/0123-arm64-dts-qcom-sm6125-enable-adsp-fastrpc-and-compute-cb.patch`](../../kernel/patches/7.3.8/0123-arm64-dts-qcom-sm6125-enable-adsp-fastrpc-and-compute-cb.patch) (`+2` DTB nodes: `601 → 603`, zero phandle renumbering) exposed `/dev/fastrpc-adsp` cleanly on boot.
3. **HexagonFS & Vendor Registry Fix:** Patched upstream `hexagonrpc v0.5.0` ([`patches/hexagonrpcd/0001-rpcd_builder-map-SM6125-QMI8658-persist-sensor-files.patch`](../../patches/hexagonrpcd/0001-rpcd_builder-map-SM6125-QMI8658-persist-sensor-files.patch)) to map SM6125's factory `acc_gyro_regdata.txt`, `qmi8658_{coid,usid}.txt`, and `registry/{config,sns_reg_config,sns_reg_version}` paths, paired with read-only Android `vendor_a` sensor JSON configs (`/opt/duo-imu/vendor-sensors/`) and SM6125 IDP `socinfo` nodes populated idempotently by [`toolkit/imu/duo-hexagonfs-prepare.sh`](../../toolkit/imu/duo-hexagonfs-prepare.sh).

### 2.2 Live Hardware Sensor Readouts, `uinput` Bridge & Overhead (`10.55.0.1`)

| Sensor Type | Hardware Model | Vendor | Discovered ADSP/SSC SUID | Measured Live Rate | Live Stationary Readout |
|---|---|---|---|---:|---|
| **Accelerometer** | **`qmi8658`** | **QST** | `0x32f208127468f7b51f4e992f84f36703` | **`20.0 Hz`** (`61` samples / 3 s) | `X = -0.1460, Y = +0.3160, Z = +9.6674 m/s²` (`\|a\| = 9.68 m/s²`) |
| **Gyroscope** | **`qmi8658`** | **QST** | `0x5e5213df785a838ea94c68e2c1c597c3` | **`20.0 Hz`** (`61` samples / 3 s) | `X = +0.0044, Y = -0.0071, Z = +0.0022 rad/s` |
| **Magnetometer (Bonus)** | **`qmc6308`** | **QST** | `0x5803b01c1d09df9ca840f80856bfee04` | **`~10.0 Hz`** (`29` samples / 3 s) | `X = +25.49, Y = -89.12, Z = -77.96 μT` |

- **`uinput` Motion Bridge (`duo-imu-bridge`):** Creates `/dev/input/event15` (`Name="Retroid Pocket Duo Lite IMU"`, `Bus=0006 Vendor=2026 Product=6125`, `PROP=40` = `INPUT_PROP_ACCELEROMETER`), streaming **`366` raw `input_event` records in `2.0 s`** (`ABS_X/Y/Z` + `ABS_RX/RY/RZ` + `MSC_TIMESTAMP`) with **`0` InputPlumber conflict** and **`0` SMMU/ADSP faults**.
- **Power & Systemd Policy:** [`hexagonrpcd-adsp-sensors.service`](../../toolkit/imu/hexagonrpcd-adsp-sensors.service) is **`enabled` + `active`** (`0.00 ctx/s`, `0.00% CPU`, `480 KiB` RSS at idle). [`duo-imu-bridge.service`](../../toolkit/imu/duo-imu-bridge.service) is installed **opt-in (`disabled` at idle)** so desktop idle remains `0.00 ctx/s` until started on demand (`20.0 ctx/s`, `~0.03%` SoC CPU while actively streaming).

---

## 3. Pillar W3-2 — `InputPlumber v0.86.0` + `0005-hide-fallback-missing-parent.patch`

- **Root Cause Fixed:** In `v0.86.0`, upstream `11330041e4` (`hide-before-open`) + `04df1e4` (`reload_children`) collided with `HIDE_DEVICES_FROM_ROOT=1` (`MoveSourceDevice`), moving `/dev/input/event{5,6}` into `/dev/inputplumber/sources/` before `GamepadEventDevice::new()` opened them (`ENOENT`). Patch [`patches/inputplumber/0005-hide-fallback-missing-parent.patch`](../../patches/inputplumber/0005-hide-fallback-missing-parent.patch) resolves moved `SOURCES_DIR/<name>` nodes atomically across `udev/mod.rs`, `manager.rs`, and `evdev.rs` AND prepends `/sys` when `manager.rs` passes bare `/devices/...` devpaths to `udevadm info` (eliminating `10–12` virtual `uinput` startup errors).
- **Live Verification (`10.55.0.1`, `GLIBC_2.39`, `-C target-cpu=cortex-a73`):**
  - **Cold Start #1, Restart Recovery #2, AND Real Full-System Cold Boot:** **`0` `ERROR` lines** (`COLD_BOOT_IP_ERRORS=0`).
  - **Devices & Profile:** `CompositeDevice0` active with `rsinput` + `aw86927`, virtual `gamepad0` + `mouse0` + `keyboard0`, and `mouse-left.yaml` (`duo-mouse.service`) loaded cleanly.
  - **10 s Settled Idle Wakeups (All 8 Threads):** **`vol=0 nonvol=0 ticks=0` (`0.00 ctx/s`, `0.00% CPU`)**.
- **Repo Sync:** Moved all 5 patches (`0001..0005`) into [`patches/inputplumber/`](../../patches/inputplumber/) and updated [`toolkit/cross/build-inputplumber.sh`](../../toolkit/cross/build-inputplumber.sh) to `VERSION=0.86.0`.

---

## 4. Pillar W3-3 — `Azahar 219d743` + Backported `07` Cached-RAM WC Staging

Backported [`toolkit/gaming/patches/07-azahar-cached-ram-wc-staging-audit.patch`](../../toolkit/gaming/patches/07-azahar-cached-ram-wc-staging-audit.patch) onto stable Wave 1 `219d743a1e69` (zero `1.04 s` dual-swapchain freeze, 100% Wave 1 `.cst` savestate parity). Runtime log confirmed `DUO_AZAHAR_CACHED_STAGING=1` (default) switches `Download` buffers from uncached `MSM_BO_WC` (`HostCoherent`) to true non-coherent **`HostCached` (`MSM_BO_CACHED`)** with `NonCoherentAtomSize` alignment and cached-RAM scratch bounce on texture uploads:

| Variant | Title & Res (`DRS=0`) | Profile | Avg FPS (`DSI-1`) | Med FPS | `1%L` FPS | `p99` ft (ms) | SD (ms) | Max ft (ms) | Spikes `>40 ms` | App GPU% (KWin%) | PWM Avg (Max) |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|---|---|
| **AZ-0 (`=0`)** | *Bravely Default* `2×` HD | Max Perf | `59.55` | `59.89` | `24.80` | `34.05` | `8.12` | `102.75` | `1` (cut) | `44.67%` (`0.02%`) | `54.2` (`60`) |
| **🏆 AZ-1 (`=1`)** | *Bravely Default* `2×` HD | Max Perf | **`59.50`** | **`59.81`** | **`31.99` (`+29.0%`)** | **`21.67` (`-12.38 ms`)** | **`3.17` (`-61.0%`)** | `114.57` | **`1`** (cut) | **`44.55%`** (`0.02%`) | **`51.8`** (`57`) |
| **AZ-0 (`=0`)** | *RE: Revelations* `1×` (`.01.cst` R1/R2) | Balanced | `32.11 / 32.11` | `34.42 / 34.75` | `14.27 / 14.50` | `63.71 / 62.65` | `19.73 / 19.47` | `97.63 / 95.60` | `306 / 297` | `65.7–66.1%` (`0.01%`) | `32.4–32.5` (`35`) |
| **🏆 AZ-1 (`=1`)** | *RE: Revelations* `1×` (`.01.cst` R1/R2) | Balanced | **`32.18 / 32.11`** | **`34.73 / 35.57`** | **`14.39 / 14.57`** | `63.69 / 63.86` | `19.83 / 19.68` | **`84.14 / 79.98` (`-13.5..-15.6 ms`)** | `305 / 302` | `66.1–66.8%` (`0.01%`) | `31.9–33.6` (`34–36`) |
| **AZ-0 (`=0`)** | *RE: Revelations* `2×` HD (`.01.cst`) | Balanced | `18.40` | `19.76` | `8.17` | `114.13` | `41.86` | `137.29` | `186` | `79.74%` (`0.02%`) | `31.4` (`35`) |
| **🏆 AZ-1 (`=1`)** | *RE: Revelations* `2×` HD (`.01.cst`) | Balanced | `18.17` | `18.11` | **`8.55` (`+4.7%`)** | `114.98` | **`41.70`** | **`120.81` (`-16.48 ms`)** | `186` | `79.81%` (`0.02%`) | `35.2` (`37`) |
| **🏆 AZ-1 (`=1`)** | *RE: Revelations* `2×` HD (`.01.cst`) | Max Perf | **`18.84`** | **`20.40`** | `7.55` | **`114.03`** | **`41.61`** | `167.48` | `192` | `82.61%` (`0.02%`) | `61.4` (`65`) |

*All 11 runs verified spotless dual-screen `1920×2040` Visual QA on both `DSI-1` & `DP-1`, `0` GPU/SMMU faults, and `0` PipeWire xruns.*

---

## 5. Batch A — Scoped `FFmpeg Venus` Wiring, `RetroArch` RomM WebDAV, N64 Recomp Sheets & 3.5 mm Jack Audit

### 5.1 A1: Scoped `/opt/ffmpeg-venus/lib-codec` `1080p60` DRM-PRIME (`libmpv` / `DuoFin` / `DuoTube`)
Putting `/opt/ffmpeg-venus/lib` in `/etc/ld.so.conf.d/` globally would have dropped Debian's `gnutls` HTTPS protocols and SW encoders. Exposing ONLY `libavcodec.so.61` via `/opt/ffmpeg-venus/lib-codec` in [`overlay/usr/local/bin/duo-venus-env`](../../overlay/usr/local/bin/duo-venus-env) (wired into `duofin.desktop` + `duotube.desktop`) alongside `hwdec=v4l2m2m,v4l2m2m-copy` in [`overlay/etc/mpv/mpv.conf`](../../overlay/etc/mpv/mpv.conf) preserves **`has_https=True` (all 75 Debian `libavformat` protocols)** and system `/usr/bin/ffmpeg` encoders while delivering full zero-copy `v4l2m2m` DRM-PRIME on live Wayland (`0` undefined `ldd -r` symbols, `0` Venus/SMMU faults):

| `1080p60` Codec (`libmpv.so.2`, Wayland) | Stock SW (`hwdec=no`) | Stock `v4l2m2m-copy` | **`duo-venus-env` `v4l2m2m` DRM-PRIME (GL)** | **`duo-venus-env` `v4l2m2m` DRM-PRIME (VK)** | HTTPS | Faults |
|---|---|---|---|---|---|---|
| **H.264 1080p60** | `60.0 FPS` · `137.7% CPU` | `60.0 FPS` · `68.4% CPU` | **`60.0 FPS` · `0/0` drop · `29.5% CPU` (`-78.6%` vs SW)** | **`60.0 FPS` · `0/0` drop · `35.0% CPU`** | **Yes** | **`0`** |
| **HEVC 1080p60** | `60.0 FPS` · `202.5% CPU` | `37.9 FPS` (choked) | **`60.0 FPS` · `0/0` drop · `28.8% CPU` (`-85.8%` vs SW)** | **`60.0 FPS` · `0/0` drop · `34.0% CPU`** | **Yes** | **`0`** |
| **VP9 1080p60** | `60.0 FPS` · `180.6% CPU` | `24.6 FPS` (choked) | **`60.0 FPS` · `0/0` drop · `30.2% CPU` (`-83.3%` vs SW)** | **`60.0 FPS` · `0/0` drop · `33.7% CPU`** | **Yes** | **`0`** |

### 5.2 A2–A5 Summary (`RetroArch` RomM WebDAV, N64 Recomp Sheets, Disk Reclaim & 3.5 mm Jack)
- **A2 (`RetroArch v1.22.2` ↔ Live RomM `5.4.1` WebDAV):** Verified `<serverUrl>/api/sync/retroarch/` (`OPTIONS 200`, `PROPFIND 207`, HTTP Basic Auth required by RetroArch's WebDAV driver). Read-only live E2E downloaded all `4/4` real state files in **`0.856 s`** (`0` errors, `0` writes). Wired dynamic zero-secret opt-in `RetroArchWebdavConfig` into `DuoRetroid` (`0600` `~/.config/duostack/duoretroid/romm_auth.json`, never in `config.json`) and verified live Wayland **`DUORETROID_SELFTEST_PASS`**.
- **A3 (Official Linux-ARM64 N64 Recomp Port Sheets):** Added SHA-256 verified port manifests (`GAME.md`, `TESTS.md`, `upstream.lock`, zero copyrighted ROMs/assets, marked unverified on Duo Lite) for [`starfox64`](../../duostack/apps/duoretroid/ports/starfox64/GAME.md) (`1.0.3`), [`banjo`](../../duostack/apps/duoretroid/ports/banjo/GAME.md) (`v1.0.2`), and [`zelda64`](../../duostack/apps/duoretroid/ports/zelda64/GAME.md) (`v1.2.2`); `watch_upstream.sh` reports `4/4 [UP_TO_DATE]`.
- **A4 + Phase 3 Disk Reclaim:** Reclaimed **`979.5 MiB`** of obsolete kernel modules/`/opt/*.bak-*` in Batch A4 plus **`1.11 GiB`** (`/opt/wine-12.0` + `.bak-*`) in Phase 3 (**`~2.1 GiB` total reclaimed**, bringing `/` from `12G` → **`14G` free / `81%` used** while keeping `7.2.11-nf-va48-a73-p3` rollback intact).
- **A5 (ALSA / UCM2 3.5 mm Headset Jack Audit on `7.3.8`):** `wcd937x_codec` RX (`sdw:2:0:0217:010a:00:4`) & TX (`sdw:3:0:0217:010a:00:3`) slaves `Attached`, `a470000.soundwire` `power/control=on`, `/dev/input/event8` jack registered, **`25/25`** UCM2 `HiFi` mixer controls verified, and PipeWire exposes all 4 `HiFi` profiles (`[Out] Headphones` `JackHWMute="Speaker"`, `[In] Headset`, `0` errors; physical TRRS/TRS insertion awaits manual plug-in test).

---

## 6. Pillar W3-4 — Honest Patched `Wine 12.0-rc2` (`01..04`) vs. `Wine 11.16 (Hangover)` Audit & Hold

Built `Wine 12.0-rc2` (`-O3 -mcpu=cortex-a73 -g0`) with **ALL 4 DuoLinux patches** ([`patches/wine/01..04-*-wine12.patch`](../../patches/wine/)):
1. **`01-winewayland-transform-and-render-scale-wine12.patch`**: Fixed Wave 2's 90° `DSI-1` portrait rotation & restored `WINE_WAYLAND_RENDER_SCALE=0.5`.
2. **`02-ntdll-wow64-hodll-and-wineinf-fex-wine12.patch`**: Zero-config `FEX-2612.1` (`libarm64ecfex.dll`/`libwow64fex.dll`) defaults in `wine.inf` + `HODLL`/`HODLL64` env overrides (`Box64` verified).
3. **`03-ntdll-arm64-cntvct-qpc-and-fast-yield-wine12.patch`**: Userspace `CNTVCT_EL0` QPC + `0` `getrusage` in `NtYieldExecution()`.
4. **`04-crt-ntdll-arm64ec-neon-dczva-memcpy-memset-wine12.patch`**: Cortex-A73 NEON + `DC ZVA` `memcpy`/`memmove`/`memset` across `msvcrt.dll`, `ucrtbase.dll`, and `ntdll.dll`.

| Workload (`FEX-2612.1 + DXVK 2.7.1 + vkd3d v3.2 V2 + Mesa 26.3.2`, Balanced) | **`Wine 11.16 (Hangover)`** | **Patched `Wine 12.0-rc2` (`01..04`)** | Δ (`12.0` vs `11.16`) | Verdict |
|---|---|---|---|---|
| **`duobench_cpu_x64.exe`** (3-run median) | `798.03 ms` (`125.3`) | **`738.17 ms` (`135.5`)** | **`+8.1%` median** (bit-exact) | Patches 3+4 win |
| **`duobench_cpu_x86.exe`** (WOW64, 3-run median) | **`715.90 ms` (`139.7`)** | `780.16 ms` (`128.2`) | `-8.2%` median (bit-exact) | `11.16` leads WOW64 |
| **`duobench_d3d12_uma_x64.exe`** (`vkd3d v3.2 V2`) | `4,286 / 4,023 MB/s` · `9.596 ms` flush | **`4,320 / 4,095 MB/s` · `9.208 ms` flush** | **`+0.8..+1.8%` RB, `-4.0%` flush** (`0/0/0`) | Parity / slight win |
| **`duobench_d3d9_x86.exe`** (`720p`, `DXVK 2.7.1`) | `9.51 FPS` (`139.75 ms` p99) | **`9.52 FPS` (`135.00 ms` p99)** | **`+0.1%` FPS, `-4.75 ms` p99** | Closed Wave 2 gap |
| **`3DMark Ice Storm`** (`720p` DX11, `d3dcompiler_46=n,b`) | `18,344` Gfx · `12,621` cold Phys · `16,476` Ov | **`18,429` Gfx · `13,120` cold Phys · `16,736` Ov** | **`+0.46%` Gfx, `+3.95%` Phys, `+1.58%` Ov** | Erased Wave 2 `-4.6%` gap |
| ***FFVI Pixel Remaster*** (`-popupwindow`, `0.5×`) | **`57.42 / 59.81 FPS` (`0` crashes, `1.91 GiB`)** | ❌ **CRASHED 4/4 (`UnityPlayer.dll+0x13F2200` `c0000005` NULL-write; `1×` `4.44 GiB` OOM)** | **STABILITY BLOCKER** | **HOLD `12.0-rc2` · KEEP `11.16` DEFAULT** |

**Engineering Verdict:** Keep **`Wine 11.16 (Hangover)` (`/usr/bin/wine`) as the global default**, remove `/opt/wine-12.0` (`1.1 GiB`) from the microSD image, and preserve all 4 verified patches (`patches/wine/01..04-*-wine12.patch`) + [`toolkit/cross/build-wine-arm64ec.sh`](../../toolkit/cross/build-wine-arm64ec.sh) in Git ready to rebase cleanly onto upstream **`Wine 12.0` stable** once the Unity `c0000005` RC2 crash is fixed.
