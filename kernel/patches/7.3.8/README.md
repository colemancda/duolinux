# SM6115 / Retroid Pocket Duo Lite — Lean K1 Kernel Series on Linux 7.3.8

This directory holds the active **Wave 2/3 Lean `K1` Kernel `7.3.8-nf-va48-a73`** patch series (`0001`–`0123`, **123 patches**) cleanly rebased onto stable **`linux-7.3.8`** (superseding `7.2.11-nf-va48-a73-p3`, which remains archived under [`../7.2.11/`](../7.2.11/) as an intact fallback).

## What Changed from `7.2.11` (`p3`) to `7.3.8`

- **8 patches dropped as already merged upstream in `linux-7.3.8`** (logged in [`dropped_upstream_7.3.8.txt`](dropped_upstream_7.3.8.txt)):
  - `gcc-sm6115` HW-ctrl trigger, `sm6115` Venus DT node, `q6afe` clk vote response (`f3c7bee984`), `drm/msm/a6xx` OPP UAF & PM resume fixes (`8128ae7af6`, `e2f57c576f`), `q6dsp` LPASS clocks drvdata (`bd6e011c81`), and **both mainline Q6DSP audio-stall fixes (`222d04cf55` + `54e89fab72`)** that previously blocked the `7.3.5` audio pipeline.
- **Refreshed from `ROCKNIX/distribution` `next` for Linux 7.3:** WCN3950 BT/pwrseq, `qcom_geni_serial`, ASoC jack detect, SM6125 DP controller, `qcom_smbx` PMI632, `lpass-macro`/SoundWire, `dpu_plane` QSEED DE (`!inline_rotation`), and two-cell `sm6125-retroid-pocket-duo-lite.dts` (`wl818s` `gpio100` HPD).
- **Linux 7.3 Out-of-Tree DRM API Adaptation (1 commit):** `drm_of_get_panel_orientation()`, `msm_gem_new(..., NULL)` 4th arg, and `wl818s` `.atomic_create_state = drm_atomic_helper_bridge_create_state`.
- **3 New Wave 2 Upstream Integrations:**
  - **`f29b683543`**: `ASoC: qcom: q6asm: fix 24-bit PCM level via media format V4/V5`
  - **`79b4a2b1af`**: `arm64: dts: qcom: sm6125: Fix QUSB2 compatible` (`"qcom,sm6125-qusb2-phy", "qcom,sm6115-qusb2-phy"`)
  - **`7310014d52`**: `soc: qcom: pd-mapper: Add support for SM6125` (built-in `CONFIG_QCOM_PD_MAPPER=y`)
- **Wave 3 Hardware 9-Axis IMU FastRPC Enablement (`0123`):**
  - [`0123-arm64-dts-qcom-sm6125-enable-adsp-fastrpc-and-compute-cb.patch`](0123-arm64-dts-qcom-sm6125-enable-adsp-fastrpc-and-compute-cb.patch) adds the `fastrpc` + `compute-cb@3` node (`iommus = <&apps_smmu 0x0043 0x0>, <&apps_smmu 0x0044 0x0>`, `qcom,nsessions = <5>`, `qcom,non-secure-domain`) under `remoteproc_adsp`'s `glink-edge`, exposing `/dev/fastrpc-adsp` (`CONFIG_QCOM_FASTRPC=y` built-in) and unlocking live hardware **9-axis `QMI8658` accel/gyro (`20 Hz`) + `QMC6308` magnetometer (`10 Hz`)** via `hexagonrpcd` + `libssc` + `duo-imu-bridge` with `0` SMMU/ADSP faults and `0.00 ctx/s` idle overhead.
- **`0083` SM6125 Venus Linux 7.3 Fix Folded In:** `0083-media-qcom-venus-enable-SM6125-AR50-with-460-MHz-tur.patch` includes `.opp_pmdomain_num = 1`, TrustZone `.cp_start`/`.cp_size`/`.cp_nonpixel_*`, and `.dec_nodename`/`.enc_nodename` on `sm6125_res` so `/dev/video0` and `/dev/video1` probe cleanly out-of-the-box on clean `7.3.8` builds.
- **All Wave 1 DuoLinux Wins Preserved:** `C51` Kryo-260 L1/L2 caches, `C52` 4-OPP `pmu@1b8e200` bwmon, stock `950 MHz` Adreno 610 GPU OPPs (no OC), ROCKNIX `#3737` DP-1 `24 bpp`/`8 bpc` + `gpio100` HPD, `656e607302` DPU `0.00 IRQ/s` idle, BWMONv4 `zone1_thres_count=3`, `tsens0 uplow GIC_SPI 275`, Venus `460 MHz` turbo OPP + 7 V4L2/HFI fixes, `qcom_smbx` thresholds + SW-control fixes, and `978f8f9b05` Q6AFE `0x100f6` suppression.

## Verification Summary (`7.3.8-nf-va48-a73` Live on `10.55.0.1`)

- **Toolchain:** Clang 21.1.8 + LLD ThinLTO (`KCFLAGS="-mtune=cortex-a73"`, `--lean-c3`, `paciasp_count=0`, `CONFIG_ARM64_VA_BITS=48`, `CONFIG_QCOM_PD_MAPPER=y`, `CONFIG_QCOM_FASTRPC=y`, `298` modules).
- **DTB Parity:** `603` nodes (`600` Wave 2 base + `1` QUSB2 + `2` `fastrpc`/`compute-cb@3` nodes; natural CPU order `cpu@0..3, cpu@100..103` preserved, zero phandle renumbering).
- **Live Gates:** `2.420 s` kernel boot, `0.00 IRQ/s` DPU/DSI/DP/tsens0 idle, `0` Q6DSP audio stalls across 32 s `S24_LE` + 5× stop/drop/restart cycles, live 9-axis `QMI8658`+`QMC6308` IMU (`0.00 ctx/s` `hexagonrpcd` idle), `duobench_cpu_x64` **`670.89 ms`** Max Perf (`+3.2%`), **`23/23` `duo-health-check.sh` PASS**, **`52/52` `verify-global-persistence.sh` PASS**, `0` GPU/SMMU/ADSP faults, `0` PipeWire xruns.

## Licensing

Kernel patches in this directory are **GPL-2.0**, matching upstream Linux. Original upstream `From:`/`Date:`/`Signed-off-by:` headers are preserved.
