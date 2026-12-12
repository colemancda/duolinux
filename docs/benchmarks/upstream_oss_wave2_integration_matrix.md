# Upstream OSS Wave 2 Integration & Live A/B Verification Matrix

- **Target Hardware:** Retroid Pocket Duo Lite (`Qualcomm SM6125`: 4× Cortex-A73 `4–7` @ `2016 MHz` + 4× Cortex-A53 `0–3` @ `1804 MHz`, Adreno 610 @ `950 MHz` — measured `vkpeak` `60.51 GFLOPS` FP32 / `115.47 GFLOPS` FP16, `5.3 GiB` non-coherent LPDDR4X UMA, `DSI-1` `1080×1920@59.812 Hz` + `DP-1` `1280×960@59.812 Hz` 8 bpc)
- **Date:** `2026-12-12`
- **Scope:** Second wave of upstream open-source integration & DuoLinux-Better innovations building directly on [Wave 1 (`5d56834`)](upstream_oss_wave1_integration_matrix.md) across **7 tested pillars**: Lean `K1` Kernel `7.3.8` rebase + Q6DSP audio proof, `vkd3d-proton v3.2` non-coherent `HOST_CACHED` `WRITE_BACK`, `Wine 12.0-rc2` side-by-side audit, `Dolphin master` (`2609-374`), `RetroArch v1.22.2`, `Azahar 2127.1+` + `07` WC staging audit, `FFmpeg 7.1.5` Venus DRM-PRIME, Tier-1 native ARM64 engines (`HashLink 2.0.0`, `UZDoom 5.0.3`, `OpenMW 0.51.0`) + `recomp.fyi` discovery, and ADSP/SSC IMU (`libssc v0.4.4`) + physical `QMI8658` hardware discovery.
- **Safety & Quality Invariants:** Every promoted winner verified live on `10.55.0.1` with **`0` GPU/SMMU faults**, **`0` PipeWire audio xruns**, direct Wayland **Visual QA**, **`duo-health-check.sh PASS=23 WARN=0 FAIL=0`**, **`verify-global-persistence.sh PASS=52 FAIL=0`**, **`duosteam-selftest 12/12 PASS`**, and **`duoretroid-selftest PASS`**. Atomic `.bak-*` backups preserved on-device for instant rollback.

---

## 1. Executive Keep vs. Hold / Rollback Engineering Verdicts

| # | Pillar / Component | Pre-Wave 2 Baseline (`b677d02`) | Wave 2 Candidates Tested | Final Verdict | Tracked Landings & Headline Hardware Impact |
|---:|---|---|---|---|---|
| **1A** | **Lean `K1` Kernel & Q6DSP Audio** | `7.2.11-nf-va48-a73-p3` (`125` patches) | `7.3.8-nf-va48-a73` (`122` patches, 8 dropped upstream, + `f29b683543` / `79b4a2b1af` / `7310014d52`, + live `0083` `sm6125_res` Venus fix) | **🏆 PROMOTE `7.3.8-nf-va48-a73`** | [`kernel/patches/7.3.8/`](../../kernel/patches/7.3.8/README.md) + [`verify-global-persistence.sh`](../../toolkit/verify-global-persistence.sh) — **`2.420 s`** kernel boot (`-45 ms`), **Q6DSP 32 s `S24_LE` + 5× stop/drop/restart = `0` stalls / `0` `-EBUSY` / `0` xruns**, **`duobench_cpu_x64` `670.89 ms` Max Perf record (`+3.2%`)**, `600/600` DTB parity, `0.00 IRQ/s` DPU/DSI/DP/tsens0 idle, `/dev/video0`+`/dev/video1` active, `23/23` health & `52/52` persistence PASS (`7.2.11` kept archived). |
| **1B** | **ADSP/SSC IMU (`libssc v0.4.4`) & `QMI8658`** | No userspace SSC IMU tooling | `/opt/duo-imu/{duo-imu-probe,duo-imu-bridge,ssccli}` (`libssc v0.4.4`, `$ORIGIN` RPATH) + QRTR `5:14` + read-only `persist` (`mmcblk1p9`) audit | **✅ KEEP `/opt/duo-imu/` OPT-IN** *(service disabled)* | [`toolkit/imu/`](../../toolkit/imu/) + [`docs/HARDWARE.md`](../HARDWARE.md) — Identified exact physical IMU: **QST `QMI8658` 6-axis Accel+Gyro** on **SSC `I2C-9` addr `0x6B`, `IRQ GPIO 81`, `5–400 Hz`, orient `(+y,+x,-z)`**. Live QRTR Service `400` (`5:14`) verified; ADSP `sns_registry` awaits FastRPC+`hexagonrpcd` (or direct Linux I2C/IIO driver) to publish SUIDs. `0.00 ctx/s` `InputPlumber v0.85.0` interference. |
| **1C** | **`FFmpeg 7.1.5` Venus DRM-PRIME** | Stock Debian `/usr/bin/ffmpeg` (`7.1.5`) | `/opt/ffmpeg-venus/` (`ROCKNIX PR #3699` `0001..0004`: zero-copy `drm_prime` + `POLLPRI` + VP9 alt-ref skip) | **🏆 KEEP `/opt/ffmpeg-venus/` SIDE-BY-SIDE** | [`patches/ffmpeg-venus/`](../../patches/ffmpeg-venus/) — **`-41%..-55%` total CPU**, **`-47%..-70%` kernel `stime`**, `+6%..+12%` effective FPS, **100% elimination of HEVC Main (`255 → 300/300`) & VP9 alt-ref (`296/346 → 300/360`, `60–80 → 0` errors) drops**, `0` Venus/SMMU faults. |
| **2A** | **Wine ARM64EC / WOW64** | `Wine 11.16 (Hangover)` (`/usr/bin/wine`) | `Wine 12.0-rc2` (`/opt/wine-12.0/`, `ntsync`, `FEX-2612.1` + `Box64` symlinks, rebased `03` QPC/Yield) | **❌ HOLD `12.0-rc2` OPT-IN · KEEP `11.16` DEFAULT** | [`toolkit/cross/build-wine-arm64ec.sh`](../../toolkit/cross/build-wine-arm64ec.sh) + [`patches/wine/03-ntdll-arm64-cntvct-qpc-and-fast-yield-wine12.patch`](../../patches/wine/03-ntdll-arm64-cntvct-qpc-and-fast-yield-wine12.patch) — `/dev/ntsync` & AVX/XState clean, `-12.2%` D3D9 init, **but fails DSI-1 Unity Visual QA (90° portrait strip, `-29.1%` FFVI FPS) & trails `11.16` `-1.1%..-4.6%`** due to 4 unported DuoLinux patches. Held side-by-side at `/opt/wine-12.0/`. |
| **2B** | **`vkd3d-proton` D3D12** | `V0`: `v2.14.1` (`arm64ec` only) | `V1`: `v3.2` stock WC (`=0`) vs `V2`: `v3.2` + DuoLinux `0001` non-coherent `HOST_CACHED` (`=1`) (`arm64ec` + `x32`) | **🏆 PROMOTE `V2` (`v3.2` + `0001` `HOST_CACHED`)** | [`patches/vkd3d-proton/0001-vkd3d-non-coherent-host-cached-writeback.patch`](../../patches/vkd3d-proton/0001-vkd3d-non-coherent-host-cached-writeback.patch) + [`build-dxvk-arm64ec.sh`](../../toolkit/cross/build-dxvk-arm64ec.sh) + [`duosteam-run`](../../overlay/usr/local/bin/duosteam-run) — **`8.1–11.4×` faster seq readback (`4,093–4,509 MB/s`)**, **`8.1–12.3×` faster strided (`2,718–2,791 MB/s`)**, **`-76%..-82.5%` latency**, **`-42%..-47%` flush RT**, **100% bit-exact** (fixing `V0` silent corruption!), `UMA=1`, + new `x32` D3D12 support. |
| **3A** | **Azahar (3DS)** | `AZ0`: Wave 1 `219d743` (`01..06`) | `AZ1`/`AZ2`: `master` `8a4f2cbe3ff5` (`2127.1+`) + `01..07` (`DUO_AZAHAR_CACHED_STAGING=0/1`) | **❌ ROLL BACK TO `AZ0` (`219d743`)** | Upstream `master` introduced a clockwork **`1.04 s` `~72 ms` dual-swapchain freeze** (`-48.2%` 1%L on *Bravely Default* `2×`, reproduced with all Duo patches OFF & without MangoHud) + breaks Wave 1 `.cst` savestates. `07` (`AZ2`) unlocked `HostCached` Download staging and beat `AZ1` on every run → queued for Wave 3 backport onto `219d743`. |
| **3B** | **Dolphin (GC / Wii)** | `DL0`: `2503` + `03`/`04` | `DL1`: `master` `cfa6508ddd16` (`2609-374`: `#14806` `JitRegCache`, `#15018` `SPSCQueue`, `#14324` `evdev poll`, `Cubeb`, rebased `03`/`04`) | **🏆 PROMOTE `DL1` (`2609-374`)** | [`toolkit/gaming/patches/03-dolphin-*.patch`](../../toolkit/gaming/patches/03-dolphin-turnip-coherent-readback-and-panel-sync.patch) + [`04-dolphin-*.patch`](../../toolkit/gaming/patches/04-dolphin-phase-a-fp16-tev-qseed3-uma.patch) — **`+16.1%` uncapped FPS** (`43.33 → 50.32 FPS`), **`-44.7%` frametime SD** (`4.21 → 2.33 ms`) on *Wind Waker* `2×` HD Balanced; locked `30.01` capped with `-2.48%` GPU, `-4.75%` CPU, **`-37%` fan PWM (`26.0 → 16.3`)**; `0` Cubeb xruns. |
| **3C** | **RetroArch** | `RA0`: `1.20.0` + `01`/`02` | `RA1`: `v1.22.2` (`69a4f0ea1e8a` + rebased `01`/`02` + WebDAV Cloud Sync + MbedTLS + PipeWire) | **🏆 PROMOTE `RA1` (`v1.22.2`)** | [`toolkit/gaming/patches/retroarch-duo/`](../../toolkit/gaming/patches/retroarch-duo/) — **`59.67 avg / 43.60 1%L` (`+2.14` 1%L)**, **`-73%` proc CPU (`125.89% → 33.96%`)**, **`-8.1 °C` CPU (`65.8 → 57.7 °C`)**, `-6.5` PWM, `0.02%` KWin GPU, native WebDAV Cloud Sync + MbedTLS, `0` xruns (`env -u PIPEWIRE_LATENCY`). |
| **3D** | **Tier-1 Native Engines & `recomp.fyi`** | `bmdhacks/hashlink`, `GZDoom 4.14.2`, `OpenMW 0.49.0`, static `watch_upstream.sh` | Upstream `HaxeFoundation/hashlink 2.0.0` (`fafde6443e0a`), `UZDoom 5.0.3` (`7910df710203`), `OpenMW 0.51.0` (`f4bec4144421`), `recomp.fyi` scanner, `nfsu2-recompiled v0.14.19` audit | **🏆 PROMOTE ALL 3 ENGINES + `recomp.fyi` · ❌ HOLD `nfsu2 v0.14.19`** | [`toolkit/cross/build-tier1-runtimes.sh`](../../toolkit/cross/build-tier1-runtimes.sh) + [`watch_upstream.sh`](../../duostack/apps/duoretroid/scripts/watch_upstream.sh) — `0` missing libs across all 3 engines, `duosteam-selftest 12/12 PASS`, live `recomp.fyi` ARM64 scanner (`StarFox64Recomp 1.0.3`, `BanjoRecomp v1.0.2`, `Zelda64Recomp v1.2.2`). `nfsu2 v0.14.19` cleanly audited (3 Android NDK/clean-room blockers). |

---

## 2. Pillar 1A — Lean `K1` Kernel `7.3.8-nf-va48-a73`, Live `0083` Venus Fix & Q6DSP Audio-Stall Proof

### 2.1 Series Rebase & Critical Live Venus Catch (`0083`)
- Rebased the entire Lean `K1` series (`122` commits in [`kernel/patches/7.3.8/`](../../kernel/patches/7.3.8/)) onto stable **`linux-7.3.8`** using Clang `21.1.8` + LLD ThinLTO (`KCFLAGS="-mtune=cortex-a73"`, `--lean-c3`, `paciasp_count=0`, `CONFIG_ARM64_VA_BITS=48`, `298` modules).
- **8 patches dropped as already merged upstream in `linux-7.3.8`** ([`dropped_upstream_7.3.8.txt`](../../kernel/patches/7.3.8/dropped_upstream_7.3.8.txt)), including both mainline Q6DSP audio-stall fixes (**`222d04cf55`** + **`54e89fab72`**).
- **3 new Wave 2 upstream integrations:** `f29b683543` (Q6ASM 24-bit PCM level V4/V5), `79b4a2b1af` (`sm6125` QUSB2 PHY compatible), and `7310014d52` (in-kernel `qcom_pd_mapper` SM6125 support).
- **DTB Parity (`600 / 600` exact node parity vs `7.2.11 p3`):** Preserved natural CPU node ordering (`cpu@0..3, cpu@100..103`), `C51` caches, `C52` 4-OPP bwmon, stock `950 MHz` GPU OPPs, `tsens0` `uplow` `GIC_SPI 275`, and `wl818s` `gpio100` HPD; the **sole semantic property change** across all 600 nodes is `phy@1613000` QUSB2 (`79b4a2b1af`).
- **Live Stage 2C Venus Catch & Fix (folded into git `0083`):** On initial cold boot of `7.3.8`, Venus failed probe (`-110` `-ETIMEDOUT`) because Linux 7.3 replaced NULL-terminated `opp_pmdomain` with `.opp_pmdomain_num = 1` in `devm_pm_domain_attach_list()` and `sm6125_res` also required TrustZone `.cp_start`/`.cp_size`/`.cp_nonpixel_*` and `.dec_nodename`/`.enc_nodename`. Folding this 7-line fix into [`0083-media-qcom-venus-enable-SM6125-AR50-with-460-MHz-tur.patch`](../../kernel/patches/7.3.8/0083-media-qcom-venus-enable-SM6125-AR50-with-460-MHz-tur.patch) restored clean `/dev/video0` + `/dev/video1` on cold boot with `0` `sync_state()` warnings and **`23/23` `duo-health-check.sh` PASS**.

### 2.2 Pre-Reboot `7.2.11-nf-va48-a73-p3` vs Active `7.3.8-nf-va48-a73` Invariants

| Invariant / Subsystem | `7.2.11-nf-va48-a73-p3` | **`7.3.8-nf-va48-a73` (Active)** | Status |
|---|---|---|---|
| **Kernel Boot Time (`systemd-analyze`)** | `2.465 s` kernel | **`2.420 s` kernel (`-45 ms`)** | **PASS** |
| **BUG / Oops / GPU / SMMU Faults** | `0` | **`0`** (`tainted=0`) | **PASS** |
| **DP-1 8 bpc (`24 bpp`) + WL818S `gpio100` HPD** | `1280×960@60`, `24 bpp` | **`1280×960@60`, `output_bpc=8`, `bpp=24`, `84848 kHz`** | **PASS** |
| **DPU / DSI / DP / `tsens0` Idle IRQ/s (5 s)** | `0.00 / 0.00 / 0.00 / 0.00` | **`0.00 / 0.00 / 0.00 / 0.00 IRQ/s`** | **PASS** |
| **BWMONv4 `zone1_thres_count=3`** | `3` (`-rw-r--r--`) | **`3` (`-rw-r--r--`, live write verified; 64 MiB burst `6,234.4 MB/s` R+W)** | **PASS** |
| **Venus V4L2 + `460 MHz` Turbo OPP** | `/dev/video0`, `/dev/video1` | **`/dev/video0`, `/dev/video1` active (post-`0083` fix; 31 HW decodes, `0` faults)** | **PASS** |
| **QUSB2 PHY (`79b4a2b1af`) & `qcom_pd_mapper` (`7310014d52`)** | Legacy `msm8996` compat / 1× Svc 64 | **`sm6125`/`sm6115` QUSB2 PHY (`IRQ 129` clean); in-kernel + userspace Svc `64` + Svc `400` (`5:14`)** | **PASS** |
| **Q6DSP Audio Proof (`222d04cf55` + `54e89fab72` + `f29b683543`)** | Backported in `p3` | **Native in `7.3.8`: 32 s `S24_LE` (`33.03 s`, `rc=0`) + 5× stop/drop/restart (`2.38–2.40 s` ea) = `0` stalls, `0` `-EBUSY`, `0` xruns, `0` `0x100f6`** | **PASS** |
| **Health & Persistence Gates** | `23/23` & `52/52` PASS | **`23/23` `duo-health-check.sh` PASS** & **`52/52` `verify-global-persistence.sh` PASS** (after `A01` regex update) | **PASS** |

---

## 3. Pillar 2B — `vkd3d-proton v3.2` (`V0` / `V1` / `V2` Non-Coherent `HOST_CACHED` Breakthrough)

Cross-compiled synthetic D3D12 UMA verification harness (`duobench_d3d12_uma_{x64,x86}.exe`) executed live on Adreno 610 Turnip (`Mesa 26.3.2-lto`, `nonCoherentAtomSize = 0x40`, `memoryTypes[0] = WC coherent`, `memoryTypes[1] = HOST_CACHED non-coherent`) testing `4 MiB` (`RB4M`) and `16 MiB` (`RB16M`) GPU->CPU `READBACK` heaps (sequential + 4-pass 64B-strided cache reuse) and `4 MiB` (`WB4M_FLUSH`) CPU->GPU custom `WRITE_BACK` `L0` heaps with full per-word bit-exact verification:

| Variant & Arch | Profile | `UMA` / Memory Path (`VKD3D_DEBUG=info`) | `RB4M` Seq MB/s | `RB4M` Strided MB/s | `RB4M` Total ms | `RB16M` Seq MB/s | `RB16M` Strided MB/s | `RB16M` Total ms | `WB4M_FLUSH` RT ms | Mismatches (`RB4M/RB16M/WB4M`) |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|---|
| **V0: `v2.14.1` `arm64ec`** | Balanced | `UMA=0` (non-coherent cached, **no sync!**) | `4,266.5` | `2,770.0` | `5.343` | `3,936.8` | `2,738.6` | `23.365` | `9.398` | ❌ **`2 / 2 / 1` CORRUPT!** |
| **V1: `v3.2` `arm64ec` (`WC=0`)** | Balanced | `UMA=1` (`928971615f` → uncached `MSM_BO_WC`) | `510.2` | `229.6` | `29.381` | `506.7` | `227.0` | `111.738` | `16.995` | ✅ `0 / 0 / 0` (bit-exact) |
| **🏆 V2: `v3.2` `arm64ec` (`CACHED=1`)** | Balanced | `UMA=1` (DuoLinux `0001` `HOST_CACHED` + `Flush/Inval`) | **`4,326.2` (`8.48×`)** | **`2,791.2` (`12.16×`)** | **`5.128` (`-82.5%`)** | **`4,092.5` (`8.08×`)** | **`2,753.6` (`12.13×`)** | **`23.307` (`-79.1%`)** | **`9.220` (`-45.7%`)** | ✅ **`0 / 0 / 0` BIT-EXACT** |
| **V1: `v3.2` `x32` (`WC=0`)** | Balanced | `UMA=1` (WC fallback; `v2.14.1` lacked `x32`!) | `395.3` | `337.9` | `25.923` | `395.1` | `338.3` | `97.628` | `18.636` | ✅ `0 / 0 / 0` (bit-exact) |
| **🏆 V2: `v3.2` `x32` (`CACHED=1`)** | Balanced | `UMA=1` (DuoLinux `0001` `HOST_CACHED`) | **`4,381.8` (`11.08×`)** | **`2,719.1` (`8.05×`)** | **`5.551` (`-78.6%`)** | **`4,238.3` (`10.73×`)** | **`2,751.3` (`8.13×`)** | **`23.232` (`-76.2%`)** | **`10.725` (`-42.4%`)** | ✅ **`0 / 0 / 0` BIT-EXACT** |
| **V1: `v3.2` `arm64ec` (`WC=0`)** | Max Perf | `UMA=1` (WC fallback) | `504.9` | `227.3` | `27.584` | `507.1` | `227.5` | `108.753` | `16.369` | ✅ `0 / 0 / 0` (bit-exact) |
| **🏆 V2: `v3.2` `arm64ec` (`CACHED=1`)** | Max Perf | `UMA=1` (DuoLinux `0001` `HOST_CACHED`) | **`4,329.5` (`8.57×`)** | **`2,790.3` (`12.28×`)** | **`5.023` (`-81.8%`)** | **`4,311.8` (`8.50×`)** | **`2,769.5` (`12.17×`)** | **`21.279` (`-80.4%`)** | **`8.673` (`-47.0%`)** | ✅ **`0 / 0 / 0` BIT-EXACT** |
| **🏆 V2: `v3.2` `x32` (`CACHED=1`)** | Max Perf | `UMA=1` (DuoLinux `0001` `HOST_CACHED`) | **`4,471.1` (`11.30×`)** | **`2,734.6` (`8.08×`)** | **`5.301` (`-77.7%`)** | **`4,501.4` (`11.39×`)** | **`2,756.3` (`8.14×`)** | **`21.135` (`-77.6%`)** | **`9.735` (`-45.9%`)** | ✅ **`0 / 0 / 0` BIT-EXACT** |

**Engineering Breakthrough:** Live hardware proved why upstream `vkd3d-proton v3.2` added `928971615f` (`v2.14.1` `V0` silently corrupted every single run on non-coherent ARM UMA) **and** why DuoLinux's [`0001-vkd3d-non-coherent-host-cached-writeback.patch`](../../patches/vkd3d-proton/0001-vkd3d-non-coherent-host-cached-writeback.patch) (`V2`, `DUO_VKD3D_CACHED_WRITEBACK=1` default) strictly dominates both: **100% bit-exact cache coherency across 30+ timed runs (`x64` + `x32`, Balanced + Max Perf, Wine `11.16` + `12.0-rc2`)** with **`8.1–12.3×` faster CPU readback** and **`-76%..-82.5%` lower total latency**. Promoted active at `/opt/duosteam/vkd3d-proton/{arm64ec,x32}/` and wired into [`overlay/usr/local/bin/duosteam-run`](../../overlay/usr/local/bin/duosteam-run) (`syswow64` `x32` support added alongside `arm64ec`).

---

## 4. Pillars 3B & 3C — `Dolphin master 2609-374` & `RetroArch v1.22.2` Live A/B

### 4.1 Dolphin (`2503` vs `master cfa6508ddd16` / `2609-374`, `Cubeb` Audio, `0` Xruns, `0` Faults)

| Variant | Title & Mode | Profile | Avg FPS | Med FPS | `1%L` FPS | `p99` ft (ms) | SD (ms) | App GPU% (KWin%) | Proc CPU% (Sys%) | PWM Avg (Max) | CPU/GPU °C |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **DL0 (`2503`)** | *Wind Waker* `2×` HD — Uncapped | Balanced | `43.33` | `48.82` | `30.24` | `31.58` | `4.21` | `45.87%` (`0.24%`) | `163.36%` (`28.86%`) | `44.2` (`46`) | `71.6 / 61.6` |
| **🏆 DL1 (`2609-374`)** | *Wind Waker* `2×` HD — Uncapped | Balanced | **`50.32` (`+16.1%`)** | **`52.71` (`+8.0%`)** | **`32.90` (`+8.8%`)** | **`28.68`** | **`2.33` (`-44.7%`)** | `50.56%` (`6.73%`) | `175.34%` (`28.45%`) | `50.2` (`52`) | `72.2 / 63.8` |
| **🏆 DL1 (`2609-374`)** | *Wind Waker* `2×` HD — Uncapped | Max Perf | **`50.71`** | **`53.08`** | **`36.51`** | **`25.49`** | **`2.12`** | `50.45%` (`6.74%`) | `174.00%` (`28.35%`) | `79.6` (`82`) | `72.2 / 62.5` |
| **DL0 (`2503`)** | *Wind Waker* `2×` HD — Capped 30 FPS | Balanced | `29.95` | `29.93` | `20.30` | `38.43` | `2.61` | `29.46%` (`0.17%`) | `130.18%` (`22.55%`) | `26.0` (`27`) | `69.6 / 58.7` |
| **🏆 DL1 (`2609-374`)** | *Wind Waker* `2×` HD — Capped 30 FPS | Balanced | **`30.01`** | `29.91` | `19.77` | `38.47` | `2.98` | **`26.98%` (`-2.48%`)** | **`125.43%` (`-4.75%`)** | **`16.3` (`-37%`)** (`42`) | `69.3 / 59.9` |
| **🏆 DL1 (`2609-374`)** | *Wind Waker* `2×` HD — Capped 30 FPS | Max Perf | **`29.91`** | **`29.91`** | **`28.16`** | **`34.72`** | **`0.38`** | `28.01%` (`3.85%`) | `125.89%` (`20.93%`) | `57.5` (`66`) | `69.3 / 59.3` |

*Notes:* Upstream `#14806` Data-Oriented `JitRegCache` + `#15018` `SPSCQueue` + `#14324` `evdev poll` + `Cubeb` audio (`Dolphin.ini` `[DSP] Backend = Cubeb`) + rebased `03`/`04` (`FP16 TEV` + `UMA ring` + `QSEED3`) delivered `+16.1%` uncapped throughput and `-37%` quieter fan PWM at locked 30 FPS. Note that `2503` `.s01` savestates are version-incompatible (in-game saves unaffected) and KWin GPU% rose `0.17% → 3.85–6.74%` (queued for Wave 3 direct-scanout audit).

### 4.2 RetroArch (`1.20.0` vs `v1.22.2` `69a4f0ea1e8a` + WebDAV Cloud Sync + MbedTLS + PipeWire, `env -u PIPEWIRE_LATENCY`)

| Variant | Workload (PS1 `4×` *Vagrant Story*, SwanStation Vulkan, Balanced) | Avg FPS | Med FPS | `1%L` FPS | `p99` ft (ms) | SD (ms) | App GPU% (KWin%) | Proc CPU% (Sys%) | PWM Avg (Max) | CPU/GPU °C | Xruns / Faults |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **RA0 (`1.20.0`)** | Boot → Intro (`w=18 s`) | `59.61` | `59.87` | `41.46` | `16.78` | `1.74` | `7.90%` (`0.02%`) | `125.89%` (`21.49%`) | `32.5` (`36`) | `65.8 / 56.1` | `0 / 0` |
| **🏆 RA1 (`v1.22.2`)** | Boot → Intro (`w=18 s`) | **`59.67`** | **`59.87`** | **`43.60` (`+2.14`)** | **`16.72`** | `1.93` | **`7.80%`** (`0.02%`) | **`33.96%` (`-73%`)** (`9.93%`) | **`26.0`** (`26`) | **`57.7` (`-8.1 °C`)** / `54.1` | `0 / 0` |
| **🏆 RA1 (`v1.22.2`)** | Real-Time 3D Intro (`w=34 s`) | **`59.93`** | `68.11` | `30.93` | `25.73` | `4.03` | `11.35%` (`0.02%`) | `40.83%` (`11.07%`) | **`0.0`** (`0`) | `60.3 / 56.1` | `0 / 0` |

Verified `HAVE_CLOUDSYNC=1` (`webdav`, `cloud_sync_driver`, `cloud_sync_url`), MbedTLS `3.6.6`, PipeWire `1.4.2`, Vulkan, Wayland, `0.02%` KWin direct scanout, and **`DUORETROID_SELFTEST_PASS`**.

---

## 5. Pillar 1C — `FFmpeg 7.1.5` Venus Zero-Copy DRM-PRIME (`ROCKNIX PR #3699`) Live A/B

Measured on live `7.3.8-nf-va48-a73` (`/dev/video0` Qualcomm Venus AR50, Balanced profile, identical synthetic `1920×1080@60` streams; `/opt/ffmpeg-venus/bin/ffmpeg` auto-negotiates `drm_prime` by default):

| Codec & Clip (`1080p60`) | Candidate | Frames Decoded | Eff. FPS | `utime` / `stime` (s) | Total CPU% | Decode Errors | Venus/SMMU Faults |
|---|---|---:|---:|---|---:|---:|---:|
| **H.264 10 s** (`600` frames) | Stock `/usr/bin/ffmpeg` | `600 / 600` | `124.6–127.3` | `0.317–0.427` / `0.610–0.663` | `21.4–25.3%` | `0` | `0` |
| **H.264 10 s** (`600` frames) | **🏆 `/opt/ffmpeg-venus` (`drm_prime`)** | **`600 / 600`** | **`133.6–134.5` (`+6.2%`)** | `0.314–0.390` / **`0.280–0.317` (`-53%`)** | **`14.5–15.5%` (`-39%`)** | **`0`** | **`0`** |
| **H.264 Seek `-ss 5.0`** (`300` frames) | Stock `/usr/bin/ffmpeg` | `300 / 300` | `115.9` | `0.169` / `0.549` | `32.9%` | `0` | `0` |
| **H.264 Seek `-ss 5.0`** (`300` frames) | **🏆 `/opt/ffmpeg-venus` (`drm_prime`)** | **`300 / 300`** | **`130.3` (`+12.4%`)** | `0.160` / **`0.163` (`-70%`)** | **`14.8%` (`-55%`)** | **`0`** | **`0`** |
| **HEVC Main 5 s** (`300` frames) | Stock `/usr/bin/ffmpeg` | ❌ `255 / 300` (`-45` dropped) | `137.2` | `0.139` / `0.531` | `36.0%` | `6` | `0` |
| **HEVC Main 5 s** (`300` frames) | **🏆 `/opt/ffmpeg-venus` (`drm_prime`)** | **✅ `300 / 300` (`0` dropped)** | `137.0` | `0.126` / **`0.227` (`-57%`)** | **`16.1%` (`-55%`)** | **`0`** | **`0`** |
| **VP9 Alt-Ref 6 s** (`360` frames) | Stock `/usr/bin/ffmpeg` | ❌ `346 / 360` (`-14` dropped) | `115.8–116.5` | `0.174–0.190` / `0.455–0.464` | `24.2–24.7%` | `60` | `0` |
| **VP9 Alt-Ref 6 s** (`360` frames) | **🏆 `/opt/ffmpeg-venus` (`drm_prime` + `0004`)** | **✅ `360 / 360` (`0` dropped)** | **`127.1–128.2` (`+10.0%`)** | `0.117–0.152` / **`0.188–0.225` (`-55%`)** | **`12.7%` (`-48%`)** | **`0`** | **`0`** |
| **VP9 Alt-Ref 5 s** (`300` frames) | Stock `/usr/bin/ffmpeg` | ❌ `296 / 300` (`-4` dropped) | `134.4` | `0.190` / `0.505` | `31.5%` | `80` | `0` |
| **VP9 Alt-Ref 5 s** (`300` frames) | **🏆 `/opt/ffmpeg-venus` (`drm_prime` + `0004`)** | **✅ `300 / 300` (`0` dropped)** | `132.9` | `0.082` / **`0.270` (`-47%`)** | **`15.6%` (`-50%`)** | **`0`** | **`0`** |

*Usage Notes:* Auto-negotiated `drm_prime` is already the default first format (do not pass `-pixel_format drm_prime` as an input option to `matroska`/`vp9_v4l2m2m`). All 10 patches are persisted in [`patches/ffmpeg-venus/`](../../patches/ffmpeg-venus/).

---

## 6. Pillars 3D & 1B — Tier-1 Native ARM64 Engines, `recomp.fyi` & Physical `QMI8658` IMU Discovery

### 6.1 Tier-1 Native ARM64 Engines (`0` Missing Libs, `duosteam-selftest 12/12 PASS`)
- **Upstream `HaxeFoundation/hashlink` `2.0.0` (`fafde6443e0a`):** Replaces `bmdhacks/hashlink` fork now that PR `#932` (`2c65b3183e` AArch64 IR-JIT) and MT varsize alloc (`562282b583`) are merged upstream. Verified `8/8` `.hdll` `dlopen` + synthetic HL v4 bytecode JIT execution (`exit=0`) at `/opt/duosteam/arm64-hashlink/`.
- **`UZDoom 5.0.3` (`7910df710203`):** Replaces stalled `GZDoom 4.14.2` with Cortex-A73 LTO native ARM64 (`Vulkan` + `GLES2` + `OpenGL` + in-tree `ZMusic` + 5 `.pk3`s + OpenAL EFX). Installed at `/opt/duosteam/arm64-uzdoom/` with `arm64-gzdoom -> arm64-uzdoom` and `gzdoom -> uzdoom` compat symlinks.
- **`OpenMW 0.51.0` (`f4bec4144421`):** Cross-compiled cleanly on Debian 13 Trixie ARM64 (system OSG + vendored Bullet/MyGUI/Recast). Verified `10/10` OSG plugins `dlopen` + live `openmw.cfg`/`defaults.bin` load (`Quitting peacefully.`).
- **`recomp.fyi` Upstream Discovery (`watch_upstream.sh`):** Extended [`duostack/apps/duoretroid/scripts/watch_upstream.sh`](../../duostack/apps/duoretroid/scripts/watch_upstream.sh) with `--recomp-fyi` / `--recomp-fyi-arm64` Atom + `.recomp.json` (`https://recomp.fyi/schema/v1.json`) scanning and curated official Linux-ARM64 RT64 Vulkan catalog (`StarFox64Recomp 1.0.3`, `BanjoRecomp v1.0.2`, `Zelda64Recomp v1.2.2`).

### 6.2 ADSP/SSC IMU Stack (`libssc v0.4.4`) & Physical `QMI8658` Discovery
- Staged `/opt/duo-imu/{duo-imu-probe,duo-imu-bridge,ssccli}` (sources persisted in [`toolkit/imu/`](../../toolkit/imu/)), patched `/opt/duo-imu/lib/*.so*` with `patchelf --set-rpath '$ORIGIN'` so all binaries run with **`0` missing libs and zero `LD_LIBRARY_PATH`**, and verified `duo-imu-bridge` introduces **`0.00 vol_ctx/s` / `0.00 nonvol_ctx/s`** interference on `InputPlumber v0.85.0`.
- Live `qrtr-lookup` confirmed **QMI Service `400` (`SNS_CLIENT_SVC_V01`) on Node `5` Port `14`** and `ssccli` received live ADSP `SNS_SUID_SENSOR` indications (`Message 768`), returning `0` SUIDs because ADSP's `sns_registry` awaits FastRPC (`CONFIG_QCOM_FASTRPC` + `hexagonrpcd` serving `persist/sensors/registry/`).
- Read-only inspection of factory `persist` (`/dev/mmcblk1p9`) uncovered the **exact physical IMU hardware**:
  - **Chip:** **QST `QMI8658`** 6-axis Accelerometer + Gyroscope (`5–400 Hz`), plus magnetometer registry entries (`mmc36xx`/`ak0991x`).
  - **Electrical Wiring:** **SSC QUP `I2C-9` (`bus_instance = 9`), I2C address `0x6B` (`107`), `400 kHz`**, **`IRQ TLMM GPIO 81`** (`irq_is_chip_pin = 1`, `irq_trigger_type = 3`), `vddio_rail = /pmic/client/sensor_vddio`, `vdd_rail = /see/rail/eLDO`.
  - **Mounting Orientation:** **`x = +y, y = +x, z = -z`**.

---

## 7. Honest Hold / Rollback Verdicts & Architectural Audits

### 7.1 `Wine 12.0-rc2` — Held Side-by-Side (`/opt/wine-12.0/`); `Wine 11.16 (Hangover)` Remains Global Default

| Workload (`Balanced`, `FEX-2612.1 + DXVK 2.7.1 + Mesa 26.3.2 m23`) | **🏆 `Wine 11.16 (Hangover)`** | **`Wine 12.0-rc2` (`/opt/wine-12.0/`)** | Δ (`12.0` vs `11.16`) | Visual QA |
|---|---|---|---|---|
| **`duobench_cpu_x64.exe`** (3-run median) | **`692.45 ms`** (`144.4`) | `700.36 ms` (`142.8`) | `-1.1%` (bit-exact) | N/A |
| **`duobench_cpu_x86.exe`** (WOW64, 3-run median) | **`756.99 ms`** (`132.1`) | `781.17 ms` (`128.0`) | `-3.1%` (bit-exact) | N/A |
| **`duobench_d3d9_x86.exe`** (`720p`, `winewayland.drv`) | **`9.67 FPS`** · `985.4 ms` init | `9.28 FPS` · **`865.1 ms` init (`-12.2%`)** | `-4.0%` FPS (`-12.2%` init) | PASS |
| **`3DMark Ice Storm`** (`720p` DX11, `d3dcompiler_46=n,b`) | **`16,969` / `18,954` / `12,419`** | `16,442` / `18,082` / **`12,481`** | `-3.11%` Overall / `-4.60%` Gfx | PASS |
| ***FFVI Pixel Remaster*** (`Load Game`, `renderScale 0.5`) | **`59.56 / 59.63 FPS`** · `1,418 MiB` · `PWM 31` | `42.23 / 42.47 FPS` · `1,710 MiB` · `PWM 45` | **`-29.1%` FPS, `+3.66×` SD** | `11.16` PASS · `12.0` ❌ **90° portrait strip!** |

**4-Patch Gap List Blocking `Wine 12.0` Promotion:**
1. Port DuoLinux's `winewayland.drv` **DSI-1 portrait-panel rotation fix + `WINE_WAYLAND_RENDER_SCALE` `wp_viewporter` scaling patch** (eliminates the 90° rotated Unity output & `-29.1%` FPS penalty).
2. Port Hangover's **`HODLL`/`HODLL64` env override** (or default `wine.inf` `HKLM\Software\Microsoft\Wow64\{amd64,x86}` to `libarm64ecfex.dll`/`libwow64fex.dll`) for zero-config fresh prefixes.
3. Port DuoLinux's **NEON-optimized `msvcrt.dll`/`ucrtbase.dll` CRT patches** to close the `-1.1%..-4.6%` CPU/D3D9/3DMark Graphics gap.
4. Add `d3dcompiler_46=n,b` override for FL `9_1` compatibility with Wine 12's builtin `d3dcompiler_46.dll`.

### 7.2 `Azahar 2127.1+` (`8a4f2cbe3ff5`) — Rolled Back to Wave 1 `219d743` (`AZ0`)

| Variant | Title (`Balanced`, `DUO_AZAHAR_DRS=0`) | Avg FPS | `1%L` FPS | `p99` ft (ms) | SD (ms) | Spikes `>40 ms` (20 s) | Download Staging Memory |
|---|---|---:|---:|---:|---:|---:|---|
| **🏆 AZ0 (Wave 1 `219d743`)** | *Bravely Default* `2×` HD | **`59.54`** | **`25.26`** *(Max Perf **`29.92`**)* | **`32.85`** | **`7.76`** *(Max **`3.78`**)* | **`2`** *(Max **`0`**)* | `HostCoherent` (WC) |
| **AZ1 (`master`, `CACHED_STAGING=0`)** | *Bravely Default* `2×` HD | `57.27` | `12.85` (`-49.1%`) | `72.18` | `9.89` | `40` (1 Hz freeze) | `HostCoherent` (`MSM_BO_WC`) |
| **AZ2 (`master`, `CACHED_STAGING=1`)** | *Bravely Default* `2×` HD | `57.45` | `13.09` (`-48.2%`) | `69.11` | `10.40` | `40` (1 Hz freeze) | **`HostCached` (`MSM_BO_CACHED`)** |

**Root Cause & Wave 3 Plan:** Upstream `2127.1+` introduced a clockwork **`1.03–1.04 s` `~72 ms` dual-swapchain stall** (confirmed identical with all DuoLinux patches disabled and without MangoHud via `VK_LAYER_MESA_overlay`) and broke Wave 1 `.cst` savestates. Active production was cleanly rolled back to `219d743`. Meanwhile, our DuoLinux-Better `07-azahar-cached-ram-wc-staging-audit.patch` (`AZ2`) fixed 3 remaining Adreno 610 WC staging anti-patterns (cached-RAM Morton/ETC1 unswizzle bounce, zero-WC-read `UnpackDepthStencilFromCached`, and `BufferType::Download` `HostCached` non-coherent priority) and beat `AZ1` on every single run — queued to backport cleanly onto `219d743` in Wave 3.

### 7.3 `codepdbh/nfsu2-recompiled v0.14.19` — Linux ARM64 Feasibility Audit
Direct Linux ARM64 Vulkan cross-compilation is blocked by 3 hard architectural constraints: (1) clean-room repo excludes the ~8.9M lines of lifted `SPEED2.EXE` guest C (`src/recomp/gen/recomp_*.c`); (2) ARM64 + DXVK-Native runtime under `android/app/src/main/cpp/` hard-requires Android NDK (`android_native_app_glue`, `AAudio`, `JNI`, `VK_USE_PLATFORM_ANDROID_KHR`, `libadrenotools`); (3) desktop `CMakeLists.txt` aborts unless 32-bit Windows MSVC. High-value finding preserved for Wave 3: `guest_runtime.cpp:checkGuestProgress()` (`4e245ba`+`71d6c7f`) implements per-thread adaptive `steady_clock` pacing (`64..1024` interval) specifically mitigating Cortex-A73 / Snapdragon 665 ARM erratum `858921` syscall overhead.

---

## 8. Server-Side `RomM 5.4.1 → 5.5.2` Migration Notes

When upgrading a self-hosted RomM server (paired with DuoRetroid and RetroArch `v1.22.2` native WebDAV Cloud Sync):
- **Headline Upstream Wins (`5.5.2`):** Optional **SQLite metadata backend** (eliminating MariaDB container RAM overhead on low-RAM hosts), **Gunicorn `--preload`** sharing worker memory pages across workers, and WebDAV / save-sync refinements aligned with RetroArch `v1.22.2`.
- **`.env` & `config.yml` Upgrade Caveats:**
  - Back up your database and `config.yml` before pulling `rommapp/romm:5.5.2`; review release notes for any renamed environment variables (`ROMM_AUTH_SECRET_KEY`, `DB_*`, OIDC/WebDAV toggles) and run schema migrations cleanly on first boot.
  - Keep existing API / WebDAV credentials strictly in your server's private `.env` (never committed to git) and re-run `duoretroid-selftest` / DuoSetup server connectivity check after upgrading to verify OpenAPI endpoint parity.

---

## 9. Final Combined Wave 2 Stack Verification — Balanced (`PWM ≤ 80`) vs. Max Performance

**Active Wave 2 Stack on `10.55.0.1`:** `Kernel 7.3.8-nf-va48-a73` (`0083` Venus fix) · `Mesa 26.3.2-lto m23` · `DXVK 2.7.1` · `vkd3d-proton v3.2 V2` (`arm64ec` + `x32`, `HOST_CACHED`) · `Wine 11.16 (Hangover)` (opt-in `/opt/wine-12.0/`) · `FEX-2612.1` (`DISKCACHE OFF`) · `Box64 main` · `libduo_sched.so v2.4` · `Dolphin 2609-374` · `RetroArch v1.22.2` · `ARMSX2 3.0.3` · `PPSSPP v2.0` · `Azahar 219d743` · `InputPlumber v0.85.0` · `HashLink 2.0.0` / `UZDoom 5.0.3` / `OpenMW 0.51.0` · `/opt/duo-imu/` · `/opt/ffmpeg-venus/`.

| Workload | Metric | **Balanced (`PWM ≤ 80`)** | **Max Performance** | Faults / Xruns | Visual QA |
|---|---|---|---|---:|---|
| **`duobench_cpu_x64.exe`** (`--scale 1`, 3-run median, A73 `4–7`) | Total ms (`Score`) · Checksum | `769.89 ms` (`129.9`, best `749.33 ms`) · bit-exact | **`670.89 ms` (`149.1` 🏆 NEW RECORD, `+3.2%` vs `7.2.11`)** · bit-exact | `0 / 0` | N/A |
| **`duobench_d3d12_uma_x64.exe`** (`vkd3d-proton v3.2 V2`) | `RB4M` / `RB16M` Seq & Strided (`WB4M` RT) | **`4,289 / 2,779`** · **`4,062 / 2,720 MB/s`** (`9.24 ms`) · `0/0/0` bit-exact | **`4,284 / 2,773`** · **`4,310 / 2,743 MB/s`** (`8.71 ms`) · `0/0/0` bit-exact | `0 / 0` | N/A |
| **`3DMark Ice Storm`** (`720p` DX11, `winewayland.drv`, KWin VSync)* | Overall / Gfx / **Physics** · PWM · GPU°C | `12,899` / `13,114` / **`12,202` (`+2.4%` vs W1)** · `PWM 45.2/78` · `69.6 °C` | `12,930` / `13,143` / **`12,237`** · `PWM 85.1/121` · `69.9 °C` | `0 / 0` | **PASS** (GT2 OSD `73.2 FPS`) |
| ***FFVI Pixel Remaster*** (`1173820`, `Load Game` + scroll, `0.5×`) | Win1 Static / Win2 Scroll (`1%L`) · GPU°C | **`59.51`** (`26.75`) / **`58.92`** (`18.64`) · `62.5 °C` | **`59.26`** (`21.61`) / **`58.99`** (`19.22`) · `61.9 °C` | `0 / 0` | **PASS** (full-bleed landscape) |
| **`Dolphin 2609-374`** (*Wind Waker* `2×` HD, Capped 30 FPS, Cubeb) | Avg / Med FPS · PWM · CPU/GPU°C | **`29.51 / 29.91`** · **`PWM 10.8 / 40`** · `72.5 / 66.4 °C` | **`29.52 / 29.91`** · `PWM 64.3 / 83` · `73.8 / 67.0 °C` | `0 / 0` | **PASS** |
| **`RetroArch v1.22.2`** (PS1 `4×` *Vagrant Story*, SwanStation Vulkan) | Avg / Med FPS · `1%L` · PWM · CPU/GPU°C | **`59.72 / 59.87`** · `33.18` · `PWM 54.7 / 72` · `68.7 / 63.8 °C` | **`59.96 / 63.88`** · **`37.31`** · `PWM 43.5 / 47` · `69.6 / 62.2 °C` | `0 / 0` | **PASS** |
| **`FFmpeg 7.1.5` Venus DRM-PRIME** (`1080p60` H.264 / HEVC / VP9) | Decoded · Total CPU% · Errors | **`100%` frames** · **`12.7–16.1%` (`-41%..-55%`)** · **`0` errors** | Identical HW decode (`0` faults) | `0 / 0` | N/A |
| **System Health & Selftest Gates** | `duo-health-check` / `verify-global-persistence` / `duosteam` / `duoretroid` | **`23/23 PASS`** · **`52/52 PASS`** · **`12/12 PASS`** · **`PASS`** | Same | `0 / 0` | N/A |

*\*Note:* On `7.3.8`, `duosteam-3dmark-runner` ran with KWin Wayland compositor VSync active (`59.812 Hz` ceiling on GT1/GT2; uncapped GT2 peak OSD reached `73.2 FPS`), while uncapped CPU-bound Physics rose to **`12,202` Bal / `12,237` Max** (`+2.4%` vs Wave 1 `11,916`).

---

## 10. Wave 3 Roadmap

1. **Direct Linux I2C/IIO Driver (or FastRPC + `hexagonrpcd`) for `QMI8658` IMU (`I2C-9` `0x6B`, `GPIO 81`):** Enable live `400 Hz` 6-axis gyro/accel motion aiming for Dolphin Wii, Azahar 3DS, and Steam Input — either via an ultra-lightweight AP Linux I2C/IIO driver on `I2C-9 0x6B` (`IRQ GPIO 81`, orient `(+y,+x,-z)`) or via `CONFIG_QCOM_FASTRPC=m` + DT `fastrpc` node + `hexagonrpcd` feeding `/persist/sensors/registry/` into `/opt/duo-imu/bin/duo-imu-bridge`.
2. **Port the 4 DuoLinux Patches onto `Wine 12.0` Stable:** Port DSI-1 `winewayland.drv` rotation + `WINE_WAYLAND_RENDER_SCALE`, `HODLL`/`HODLL64` env override, NEON `msvcrt`/`ucrtbase` CRT, and `d3dcompiler_46=n,b` override so `Wine 12.0` stable can cleanly supersede `Wine 11.16 (Hangover)` with full `FEX-2612.1` AVX/XState parity.
3. **Backport Azahar `07` Cached-RAM WC Staging Patch onto `219d743`:** Land `07-azahar-cached-ram-wc-staging-audit.patch` (`HostCached` Download staging + zero-WC-read D24S8 + cached Morton/ETC1 bounce) onto proven `219d743` (or bisect upstream `2127.1+`'s `1.04 s` dual-swapchain freeze).
4. **Dolphin `2609-374` KWin Direct-Scanout Recovery:** Investigate why `DL1`'s Wayland swapchain rose from `0.17%` to `3.85–6.74%` KWin GPU% to reclaim an extra `~4–6%` Adreno 610 headroom on top of `+16.1%`.
5. **Upstream `InputPlumber v0.86.0` Parent-Device Fix:** Fix `11330041e4` (`hide-before-open`) parent resolution for serial `rsinput` (`event5`) and I2C `aw86927` (`event6`) while preserving `0.00 ctx/s` idle overhead.
6. **Refresh Flashable microSD Image to `v0.3.0`:** Bundle the complete Wave 1 + Wave 2 stack (`Kernel 7.3.8`, `Mesa 26.3.2`, `FEX-2612.1`, `Box64 main`, `vkd3d-proton v3.2 V2`, `ARMSX2 3.0.3`, `Dolphin 2609-374`, `RetroArch v1.22.2`, `PPSSPP v2.0`, `UZDoom 5.0.3`, `OpenMW 0.51.0`, `HashLink 2.0.0`, `/opt/ffmpeg-venus/`, `/opt/duo-imu/`) into a fresh reproducible microSD release image.
