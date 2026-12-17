# Wave 4 Full-System Comparative Refresh, Power/Battery Matrix & 15-Minute Thermal Heat-Soak

> **Date:** `2026-12-14` · **Hardware:** Retroid Pocket Duo Lite (`SM6125`: `4× Cortex-A73` `2016 MHz` + `4× Cortex-A53` `1804 MHz`, Adreno 610 `950 MHz`, `5.3 GiB` RAM, `6,134 mAh` / `23.31 Wh` battery pack) · **Stack:** Kernel `7.3.8-nf-va48-a73` (`uclamp_min=512`), `Mesa 26.3.2-w4`, `FEX-2612.1` `0010` (`MODE=3`), Clang-19 IR PGO (`Box64`, `Dolphin`, `Azahar`, `PPSSPP`), `ARMSX2 3.0.3 W4`, `DXVK 2.7.1` `0001..0006`, `vkd3d-proton v3.2 V2`, live 9-axis `QMI8658`+`QMC6308` IMU · **Faults:** `0` GPU/SMMU/ADSP faults (`tainted=0`).
>
> **Machine-Readable Datasets:** [`cpu_post_w4.json`](cpu_post_w4.json) · [`system_post_w4.json`](system_post_w4.json) · [`power_thermal_soak_w4.json`](power_thermal_soak_w4.json) · [`wave4_daily_driver_imu_dp1_audit.json`](wave4_daily_driver_imu_dp1_audit.json)

<div align="center">
  <img src="../assets/power_thermal_profile.png" alt="DuoLinux SM6125 real-world power draw, battery life, dual-screen cost, and 15-minute sustained thermal heat-soak" width="100%" />
</div>

---

## 1. Full-Stack Comparative Refresh (`M9 · Dec 05` → `Wave 4 · Dec 14`)

Closing the 3-column gap on [`performance_progression.png`](../assets/performance_progression.png) with identical `cpu-full-suite.sh` (2-iteration median) and cross-system runs on the live Wave 4 stack:

| Subsystem & Metric | `M9` (`7.2.11` / `Mesa 26.3.1`, Dec 05) | **Wave 4 (`7.3.8` / `Mesa 26.3.2-w4`, Dec 14)** | Delta (`W4 vs. M9`) |
|---|---:|---:|---|
| **`3DMark Ice Storm` Max Physics (`4× A73`)** | `13,608` (`43.20 FPS`) | **`13,949` (`44.28 FPS`) ★ ALL-TIME RECORD** | **`+341 pts (+2.51%)`** (`+68%` vs M2) |
| **`3DMark Ice Storm` Suite Balanced / Max** | `15,543` / `15,984` | **`17,512` / `17,640`** (Peaks `17,809` / `17,780`) | **`+12.7%` Bal / `+10.4%` Max** |
| **`S6 FEX-2612` `duobench_cpu_x64` (`s=3`)** | `2,178.0 ms` (`137.8 pts`) | **`2,090.24 ms` (`143.55 pts`)** | **`-87.8 ms (+4.20% faster)`** |
| **`S6 Box64` PGO `duobench_cpu_elf` (`s=3`)** | `1,988.6 ms` | **`1,967.66 ms` (`152.45 pts`) ★ RECORD** | **`-20.9 ms (+1.06% faster)`** |
| **`S1 CRC32+ARX 4T`** | `5,102 MB/s` | **`5,279.95 MB/s` ★ RECORD** | **`+3.49%`** (`3.78×` vs PRE) |
| **`S4 getpid()` Syscall** | `136.51 ns` | **`136.41 ns` ★ RECORD** | **`211.1×`** vs PRE (`28,802 ns`) |
| **`duobench_d3d11_x64` `10p` (Bal / Max)** | `26.02` / `26.00 FPS` (`668.6 ms` init) | **`28.81` / `29.38 FPS` ★ (`235.03 ms` init ★)** | **`+10.7% / +13.0% FPS · 2.84× faster init`** |
| **`duobench_d3d11_x64` `12p` (Bal / Max)** | `22.37` / `22.36 FPS` | **`25.20` / `25.58 FPS` ★ (`264.99 ms` init)** | **`+12.7% / +14.4% FPS`** |
| **`duobench_d3d9_x64` `24p` (Balanced)** | `6.87 FPS` (`1,170.9 ms` init) | **`8.19 FPS` ★ (`249.27 ms` init ★)** | **`+19.2% FPS · 4.70× faster init`** |
| **`glmark2-es2-wayland` Offscreen 5-Scene Max** | `381` (`599/511/390/396/14`) | **`411` ★ (`656/542/420/429/15`)** | **`+7.9%` OpenGL ES throughput** |
| **`vkpeak` (`950 MHz`) FP32 / FP16 / D2D** | `60.51 / 115.47 GF` · `4.11 GB/s` | **`60.45 / 115.42 GF` · `4.36 GB/s`** | Parity compute · **`+6.1%` D2D copy** |
| **Kernel + initrd Boot (`systemd-analyze`)** | `2.625 s` | **`2.167 s` ★ RECORD** | **`-17.4%`** (`8.29×` vs early `17.96 s`) |
| **Core-4 C++20 Daemons (RSS / Unique PSS)** | `14.99 / 3.07 MiB` | **`12.65 / 2.27 MiB` ★ RECORD** | **`-15.6%` RSS / `-26.1%` PSS** |
| **`InputPlumber 0.86.0` & `hexagonrpcd` Idle** | `0.000%` / N/A | **`0.000%` / `0.000%` CPU** | Live 9-axis IMU @ **`19.9 Hz`** (`0.001 rad/s` noise) |
| **Internal Storage (`mmcblk1p89`, `fio` direct)** | Unmeasured | **`293.0 MB/s` Seq Read · `175.0 MB/s` Write** | **`36,737` 4K QD16 Read IOPS** (`3,728` QD1) |
| **DuoStack Selftests (`duosteam` / `duoretroid`)** | PASS / PASS | **PASS / PASS** | `0` crashes, `0` faults |

---

## 2. Real-World Power Draw, Battery Life & Dual-Screen Overhead

Measured live on `10.55.0.1` via the Qualcomm **PMI632 PMIC hardware IIO ADC** (`in_voltage_usb_in_v_div_16_input × in_voltage_usb_in_i_uv_input × 2.50 A/V` per Qualcomm `smb5-lib.c` `0.4 V/A` buck scale + `max(0, -I_bat × V_bat)`) while locked in battery charge-cap passthrough (`status=Not charging`, `I_bat=0`, `DSI-1` at `18%` / `47` brightness). Estimated battery hours use the exact pack capacity (`6,134 mAh × 3.80 V = 23.31 Wh`, conservative lower bound since USB-to-VPH buck losses slightly overstate battery draw):

| Real-World Workload (Process-Verified Live) | Profile | Avg Power (`W`) | Est. Battery (`h`) | Peak `A73 / GPU °C` | Peak Fan `PWM` |
|---|---|---:|---:|---:|---:|
| **Idle Desktop — Single-Screen (`DSI-1` only)** | Balanced | **`1.27 W`** | **`18.32 h`** | `52.8 / 51.9 °C` | `0–38` |
| **Idle Desktop — Dual-Screen (`DSI-1 + DP-1`)** | Balanced | **`2.49 W`** | **`9.35 h`** | `52.5 / 50.3 °C` | `0` |
| **`1080p60` Venus AR50 HW Video (`duo-venus-env`)** | Balanced | **`3.22 W`** | **`7.24 h`** | `51.6 / 50.6 °C` | `28` |
| **Heavy ARM64EC 3D (`duobench_d3d11` `10p`)** | Quiet | **`5.15 W`** | **`4.53 h`** | `58.3 / 69.0 °C` | `32` |
| **Heavy ARM64EC 3D (`duobench_d3d11` `10p`, 15-min Soak)** | Balanced | **`5.18 W`** | **`4.50 h`** | `67.4 / 72.5 °C` | `52–57` (`78` peak) |
| **SNES Cycle-Accurate (`bsnes_mercury_balanced` + CRT)** | Balanced | **`5.54 W`** | **`4.21 h`** | `67.4 / 55.8 °C` | `36` |
| **Steam *FFVI Pixel Remaster* (`540p`, Wine+FEX M3)** | Balanced | **`5.62 W`** | **`4.15 h`** | `74.5 / 65.8 °C` | `52` |
| **GameCube `1.5×` HD (`Dolphin PGO` *Wind Waker*)** | Balanced | **`5.80 W`** | **`4.02 h`** | `69.3 / 64.5 °C` | `37` |
| **Heavy ARM64EC 3D (`duobench_d3d11` `10p`)** | Max Perf | **`5.92 W`** | **`3.93 h`** | `69.3 / 72.5 °C` | `90–94` |
| **Steam *Brotato* (`60 Hz`, Tier 1 Godot 3)** | Balanced | **`6.17 W`** | **`3.78 h`** | `68.3 / 69.0 °C` | `48` |
| **GameCube `1.5×` HD (`Dolphin PGO` *Wind Waker*)** | Max Perf | **`6.65 W`** | **`3.50 h`** | `70.9 / 65.4 °C` | `85` |

- **Exact Dual-Screen (`DP-1` 4.2" IPS) Overhead:** Turning `DP-1` off saves **`1,220 mW`** at idle (`2.49 → 1.27 W`, doubling idle runtime from `9.35 h` to `18.32 h`) and **`1,488 mW`** during heavy 3D gaming (`4.36 → 2.87 W` on the same D3D11 pass) with **zero frame-rate penalty (`+0.21 FPS` delta)**.

---

## 3. 15-Minute Sustained Thermal Heat-Soak (`Balanced PWM ≤ 80` vs. `Max Perf` Tail)

Continuous full-SoC ARM64EC 3D load (`duobench_d3d11_x64` `1200×675` `10p`, `~95%` Adreno 610 + 4× A73 Wine+FEX+DXVK) for **`911 s` (`15m 11s`, `46` back-to-back chunks)** in **Balanced Mode (`PWM ≤ 80`)**, immediately followed by a **`139 s` (`2m 19s`) Max Performance tail**:

- **Zero Thermal Throttling:** Minute-1 average **`30.42 FPS`** → Minute-15 average **`30.36 FPS`** = **`99.78%` FPS retention** (`0` GPU/SMMU faults)!
- **Thermal & Acoustic Equilibrium:** `GPU` plateaued flat at **`72.5 °C`**, `A73` held `63–68 °C`, `Battery` rose only **`+0.5 °C`** (`36.8 → 37.3 °C`), and `duo-fan` settled quietly at **`PWM 52–57` (`~7,000–7,331 RPM`)** — well below the `PWM 80` acoustic cap!
- **Balanced vs. Max Perf Heat-Soaked Tail:** Switching to Max Performance immediately after the 15-minute soak yielded **`30.35 FPS`** (identical on GPU-bound load) while raising power **`+10.8%`** (`5.18 → 5.74 W`, `-0.44 h` battery) and spiking the fan **`+35–40 PWM` (`PWM 91–94` / `9,814 RPM`)**.

---

## 4. Track 3A Real-Gameplay Updates & Platform Fixes Caught Live

1. **Wave 4 Matched Max Perf *Final Fantasy VI Pixel Remaster* (Visual-QA Verified Snowy Narshe Town):**
   - **Standing (`540p → 1080p`, `PWM 77`):** **`55.65 avg / 55.60 med / 47.67 1%L / 1.18 ms SD`** (**NEW ALL-TIME MAX RECORD**, `+1.59 avg / +7.28 1%L` vs. Wave 1 Max `54.06 / 40.39`).
   - **Active Walking (`540p → 1080p`, `PWM 83`):** **`49.50 avg / 55.95 med`** (**NEW ALL-TIME MAX RECORD**, `+3.24 avg (+7.0%) / +9.49 med (+20.4%)` vs. Wave 1 Max `46.26 / 46.46`).
2. **Caught & Fixed Live `dolphin-duo` PGO Packaging Bug:** Wave 4's Clang-19 PGO `dolphin-emu` dynamically linked `libSDL3.so.0` without a runtime search path; bundled `libSDL3.so.0` into `/opt/dolphin-duo/lib/`, added `LD_LIBRARY_PATH` + `XAUTHORITY` auto-resolution to [`overlay/usr/local/bin/dolphin-duo`](../../overlay/usr/local/bin/dolphin-duo), and verified live *Wind Waker* `1.5×` execution (`5.80 W` Bal / `6.65 W` Max).
3. **Honest Backlog Checks:** *One Way Heroics* (`266210`) reached the official `Steam.exe` launch handoff under `--steam-mode real` within the 75 s cold-boot window without completing gameplay capture; *Eiyuden Chronicle: Rising* (`1658290`) exceeded the 5-min download cap; and RomM `n64` holds `0` ROMs, so `zelda64`/`starfox64`/`banjo` stay honestly `Ready for testing` until a user-supplied `.z64` ROM is added.

---

## 5. Daily-Driver Polish, Zero-Idle Cemuhook DSU IMU & Dual-Screen Forensic DRAM/Thermal Fix (`2026-12-16`)

Full machine-readable audit in [`wave4_daily_driver_imu_dp1_audit.json`](wave4_daily_driver_imu_dp1_audit.json) (`0` GPU/SMMU/ADSP faults, `duo-health-check.sh PASS=23 WARN=0 FAIL=0`):

1. **Zero-Idle Cemuhook DSU (`127.0.0.1:26760`) + `uinput` 9-Axis IMU ([`toolkit/imu/duo-imu-bridge.c`](../../toolkit/imu/duo-imu-bridge.c)):**
   - Upgraded `duo-imu-bridge` with a native **Cemuhook DSU v1001 UDP server** (IEEE CRC-32, slot 0) alongside standard `uinput` (`Retroid Pocket Duo Lite IMU`), enabled by default in `--on-demand` zero-idle mode on Cortex-A53 (`CPUAffinity=0 1 2 3`, `3.1 MiB` RSS, `C07` A73 isolation PASS).
   - **Live E2E Verified:** **`0.00 ctx/s`** (`0` context switches over 3 s) before and after client disconnect (auto-closes `QMI8658` sensors 5 s after last subscriber leaves), **`18.8 Hz`** active DSU motion stream (`|a| = 0.977 g`, idle gyro noise `0.00–0.06 °/s`), pre-wired into **Dolphin** (`DSUClient.ini`) and **Azahar** (`qt-config.ini` `engine:cemuhookudp`).
2. **Wave 4 Live Audit of All 10 DuoStack Apps + 3.5 mm PipeWire/UCM2 (`10/10 PASS`):**
   - Verified every app live on Kernel `7.3.8` + `Mesa 26.3.2-w4` with **`0` QML/GL/Wayland errors** and **`0` faults**: `DuoFin` (`99.65 MiB` PSS), `DuoTube` (`127.46`), `DuoBooks` (`43.93`), `DuoManga` (`74.00`), `DuoRead` (`105.48`), `DuoSpot` (`43.20`), `DuoRetroid` (`77.59`), `DuoSteam` (`63.73`), `DuoSetup` (`37.95`), and `DuoLite Control` (`/usr/local/bin/duo-controller`, `30.28 MiB` PSS). Confirmed PipeWire `effect_input.speaker_loudness` (`0` ERR, `0.0us` idle) and `wcd937x` `RX_HPH` / `AW88166` controls intact.
3. **SM6125 DRAM Forensic Audit & Real Dual-Screen Root-Cause Fix (Both Screens Stay ON!):**
   - **DRAM Silicon Ceiling Verified:** SM6125 RPM firmware hard-clamps single-channel LPDDR4X BIMC at `1804.8 MHz` (`14.4384 GB/s` wire peak). Both `apps_proc` (`14,438,400/7,219,200`) and `5900000.gpu` (`7,216,000 / 4 B ebi = 1804.0 MHz`) already hit 100% of hardware BIMC, achieving **`13.30 GB/s` (`92.1%` wire peak)** on `4 MB DC ZVA`, **`11.97 GB/s`** 4T write, **`10.38 GB/s`** 4T read, and `mTHP` hit rates of `99.53% / 96.69% / 86.0%`. Properly A73-pinned 4-thread DRAM copy with **both screens ON vs. `DP-1` OFF** is **`8.25` vs. `8.31 GB/s`** (**only `0.7%` difference** — DPU UBWC `sspp_9` scanout is **not** a DRAM bottleneck, and toggling DPU `disable_danger` `0/1` changes 4T copy by `< 0.2%`).
   - **Real Dual-Screen Bug Found & Fixed ([`duo-brightness-guard.cpp`](../../tools/duo-daemons/duo-brightness-guard.cpp), [`duo-lid.cpp`](../../tools/duo-daemons/duo-lid.cpp)):** Forensic `pm_genpd_summary` / `regulator_summary` / PMI632 backlight sweeps revealed why dual-screen gaming ran hotter and dipped A73 clocks by `-60 MHz` in Balanced mode: while `DP-1`'s physical 1-lane HBR1 (`270 MHz`) WL818S bridge + `VDD_CX = 128 (SVS)` is fixed board hardware (`~1.44 W` at `BL=0`), **`serial0-0` (bottom panel backlight) was stuck at `255/255` (`100%` max blast)** on cold boot and after every lid open (`duo-lid.cpp` hardcoded `"255"`), dumping **`~0.80 W`** of avoidable waste heat while `DSI-1` sat at `47/255` (`18%`).
   - **Verified Fix (Both Screens ON, `DSI-1=47` + `serial0-0=47`):** Syncing `serial0-0` to `DSI-1` on startup in `duo-brightness-guard` (while cutting idle polling wakeups **`-67%`**, `1 s → 3 s`) and preserving saved top/bottom brightness in `duo-lid` cut idle board power **`-22.2%`** (`~0.80 W`) and restored **`+57 MHz`** of Balanced A73 Physics headroom (`1879 → 1936 MHz`) + **`+2.99%` `3DMark Ice Storm` `GT2`** (`82.37 → 84.83 FPS` temp-matched under pure `winewayland.drv`, `Physics 13,476–13,749`) **with both screens fully active**.
