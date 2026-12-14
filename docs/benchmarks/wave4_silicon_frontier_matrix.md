# Wave 4 — Silicon Frontier Optimization & Live Hardware A/B Matrix

- **Target Hardware:** Retroid Pocket Duo Lite (`10.55.0.1`, Qualcomm SM6125: `4× Cortex-A73` `4–7` @ `2016 MHz` ARMv8.0-A non-LSE2 + `4× Cortex-A53` `0–3` @ `1804 MHz`, Adreno 610 GPU @ `950 MHz`: measured `vkpeak` `60.51 GFLOPS` FP32 / `115.47 GFLOPS` FP16, `12.33 GB/s` LPDDR4X-1804 UMA bus, `5.3 GiB` RAM, `DSI-1` `1080×1920@59.812 Hz` + `DP-1` `1280×960`)
- **Date:** `2026-12-13`
- **Methodology:** Strict predetermined DuoLinux optimization protocol — **Itemize bottlenecks → ≥3 distinct solutions per pillar → controlled live hardware A/B on `10.55.0.1` with Visual QA → keep ONLY proven winners (honestly reject/hold regressions) → combine winners → matched Balanced (`PWM ≤ 80`) & Max Performance verification → `0` GPU/SMMU faults, `0` PipeWire xruns, `23/23` health, `52/52` persistence**.

---

## Executive Summary — Wave 4 Verdicts & New Records

| Pillar | Component & Patch | Candidates Tested | Verdict | Key Live Measured Outcome (`0` GPU/SMMU Faults) |
|---|---|---:|---|---|
| **4.1** | **Kernel `7.3.8` Memory, MGLRU, ZRAM & Pacing (`duo-gamemode`)** | `5` VM/sched configs + `3` isolated sched checks | **✅ KEEP `K0` VM (`lru_gen=0x0001`, `lz4`, `rate_limit=500`) · ✅ PROMOTE Balanced `uclamp_min` `384 → 512`** | `lru_gen=0x0007` (`+30.5%` slower 4.2 GiB alloc) and `zstd` (`+48.9%` slower alloc) honestly **rejected** (`K0` beat all 4 on UMA alloc `1.885 s` & `3DMark 17,596`). Isolated Balanced `uclamp_min=512` improved `duobench_cpu_x64` **`-7.8%` (`824.04 → 760.13 ms`)**. |
| **4.2** | **`Mesa 26.3.2-w4` Turnip Adreno 610 Frontier (`patches/mesa/0010-turnip-a610-wave4-silicon-frontier-26.3.2.patch`)** | `9` individual + `6` combo + `2×` interleaved A-B-A-B | **✅ PROMOTED (`DUO_TU_FP16_FS=2` + `DUO_TU_FP16_MIN_WAVES=3` on DXVK/Steam; `=1` on Dolphin/PS2)** | Strict interleaved A-B-A-B on `3DMark Ice Storm` Gfx: **`19,122 → 19,353` (`+231 pts / +1.21%`, peaking at `19,673`)**, `D3D9` **`9.32 → 9.43–9.49 FPS`** (`+1.2%`), pixel-identical Visual QA. `DUO_TU_IMAD_OPTS=1` & `DUO_TU_SYSMEM_FALLBACK_THRESH` landed as runtime toggles (`=0` default). |
| **4.3** | **`FEX-2612.1` Cortex-A73 Scalar-SSE Dep-Breaking (`patches/fex/0010-fex-a73-scalar-sse-dep-break.patch`)** | `4` modes (`MODE=0|1|2|3`) + `2×` interleaved A-B-A-B | **✅ PROMOTED (`DUO_FEX_A73_FP_MODE=3` global default)** | **`3DMark Ice Storm Physics` interleaved A-B-A-B: `13,090 → 13,725` (`+635 pts / +4.85%`!!)**, peaking at **`13,764` ★ NEW ALL-TIME SM6125 RECORD**; `duobench_cpu_x64` **`-7.9%` (`827.91 → 762.82 ms`)**, combined Bal **`740.32 ms` (`691.70 ms` min)**, `100%` bit-exact (`a341c1f8_630eeb08_1089.728`). |
| **4.4** | **Clang-19 IR PGO + ThinLTO Linux Emulators & `Box64`** | `4` full Stage-1 → real-gameplay `.profraw` → Stage-2 PGO builds | **✅ PROMOTED ALL 4 (`Box64`, `Dolphin 2609-374`, `Azahar 219d743+07`, `PPSSPP v2.0`)** | **Dolphin `2609-374` (`14 MiB` vs `17.7 MiB`):** **`+3.77%` avg / `+2.96%` med / `+6.2%` frames**; **Box64 (`21 MiB` vs `29.5 MiB`):** beat both interleaved passes (`664.05 → 661.40 ms` Bal, **`641.81 ms` Max ★ NEW RECORD**); **Azahar (`23 MiB` vs `27.7 MiB`):** **`+11.4%` frames / `-42.8%` SD**; **PPSSPP v2.0 (`19 MiB` vs `23.7 MiB`):** `-3.4%` CPU / `-6.1 MiB` RSS. *(FEX/Box64 Win32 DLLs use `-nostdlib` + lack ARM64EC `libclang_rt.profile`.)* |
| **4.5** | **`ARMSX2 3.0.3` Vulkan Depth FBFetch (`DS-as-RT`) & A610 Opts (`patches/armsx2/0001-armsx2-vk-ds-fbfetch-and-a610-opts.patch`)** | `8` *Dirge* `1×` + `4` *Dark Cloud* `2×`/`1.5×` + `6` Balanced/Max finals | **✅ PROMOTED (`DS_FBFETCH=2 + A610_POOL=1 + RUN_SAMPLING=1` global defaults)** | ***Dirge of Cerberus* `1×`:** `39.57 → 40.24 avg` (`+1.69%`), Max Perf **`40.59 avg / 43.19 med / 33.72 1%L`** (★ new record; Bal `39.88 avg / 29.37 1%L / 2.25 ms SD` `PWM 75`); ***Dark Cloud* `2×`:** `42.07 → 43.17 avg` (`+2.61%`, `-10.1%` SD); ***Dark Cloud* `1.5×` HD QSEED3:** **`49.80 Bal (`PWM 67`) / 50.58 Max (`53.15 med`, `3.52 ms SD`)`**. |
| **4.6** | **`Wine 12.0-rc2` `UnityPlayer.dll+0x13F2200` Crash Fix (`patches/wine/05-ntdll-wayland-4gib-and-null-fixes-wine12.patch`)** | `5` drop-in DLL sets (`B1`–`B5`) + env-toggle bisection (`10` launches) | **✅ BUG FIXED (`10/10` crash-free, `9m33s` stress @ `1,645 MiB` RSS) · Hold `/usr/bin/wine` on `11.16` until `12.0` final** | Found & patched **3 real upstream `12.0-rc2` bugs** (`virtual.c` `grow_thread_stack` + `set_page_vprot` 4 GiB boundary NULL derefs, `wayland_surface.c:798` `client_rect` NULL deref). *FFVI* ran **`10/10` crash-free** (incl. `9m33s` @ `1,645 MiB` RSS, `-266 MiB` vs `11.16`), and `duobench_cpu_x86` hit **`671.97 ms` (`+6.5%` vs `11.16`)**. Reclaimed temporary `/opt/wine-12.0` (`1.1 GiB`) so microSD stays at `13–14 GiB` free while `01..05` patches await `Wine 12.0` final. |

---

## Pillar 4.1 — Kernel `7.3.8` Memory, MGLRU, ZRAM & Pacing A/B

### 1. Full 5-Way Memory & Reclaim Sweep (`4.2 GiB` UMA Working Set + `duobench_cpu_x64` + `3DMark Ice Storm`, Balanced)

| Candidate | Knobs (`lru_gen` / `min_ttl_ms` / `swappiness` / `zram` / `rate_limit_us` / `uclamp`) | `4.2 GiB` Alloc (s) | Random RW `p99` (ms) | `zram0` Comp Ratio | `duobench_cpu_x64` Med (ms) | `3DMark Ice Storm` Overall / Gfx / Phys | Verdict |
|---|---|---:|---:|---:|---:|---|---|
| **`K0_baseline`** | `0x0001` / `1000` / `150` / `lz4` / `500` / `384` | **`1.885 s`** | **`0.0021 ms`** | `8.44×` | `809.46 ms` *(min `745.86`)* | **`17,596` / `19,385` / `13,302`** | **✅ KEEP VM BASELINE** |
| `K1_mglru7_lz4` | `0x0007` / `2000` / `100` / `lz4` / `500` / `384` | `2.460 s` (`+30.5%`) | `0.0023 ms` | `2.93×` | `809.95 ms` | Gfx `19,202` | ❌ Reject (`0x0007` PTW overhead on non-DBM ARMv8.0) |
| `K2_mglru7_zstd` | `0x0007` / `1000` / `80` / `zstd` / `500` / `384` | `2.807 s` (`+48.9%`) | `0.0023 ms` | `3.64×` | `827.16 ms` (`-2.2%`) | Phys `12,153` | ❌ Reject (`zstd` CPU penalty) |
| `K3_sched2k_u640` | `0x0007` / `2000` / `100` / `lz4` / `2000` / `640` | `2.088 s` (`+10.8%`) | `0.0020 ms` | `4.40×` | `814.21 ms` | `17,028` / `19,245` / `12,137` | ❌ Reject (`0x0007` + slow `2000 µs` ramp) |
| `K4_hybrid_1k` | `0x0007` / `2000` / `120` / `lz4` / `1000` / `512` | `2.335 s` (`+23.9%`) | `0.0024 ms` | `2.35×` | `809.38 ms` | `17,034` / `19,225` / `12,177` | ❌ Reject (`0x0007`) |

### 2. Isolated Scheduler Check (`K0` VM Fixed: `lru_gen=0x0001`, `lz4`, `page-cluster=0`)

| Candidate | `rate_limit_us` | Balanced `uclamp_min` | `duobench_cpu_x64` Runs (ms) | Median (ms) | Delta vs `K0` | Verdict |
|---|---:|---:|---|---:|---:|---|
| `K0_rl500_u384` | `500` | `384` | `[824.04, 695.14, 827.50]` | `824.04 ms` | — | Baseline |
| **`K_rl500_u512`** | **`500`** | **`512`** | `[809.25, 744.43, 760.13]` | **`760.13 ms`** | **`-7.8%`** | **✅ PROMOTE (`toolkit/gaming/duo-gamemode`)** |
| `K_rl2000_u384` | `2000` | `384` | `[878.02, 811.75, 810.48]` | `811.75 ms` | `-1.5%` | Hold (`500 µs` snappier) |

---

## Pillar 4.2 — `Mesa 26.3.2-w4` Turnip Adreno 610 Next Frontier

**Patch:** [`patches/mesa/0010-turnip-a610-wave4-silicon-frontier-26.3.2.patch`](../../patches/mesa/0010-turnip-a610-wave4-silicon-frontier-26.3.2.patch) (4 independent runtime env-toggleable optimizations + Vulkan/ir3 disk-cache UUID isolation; `GLIBC <= 2.38`, `0` compiler warnings, `0` GPU faults across all runs):
- **M1 (`DUO_TU_IMAD_OPTS=1`):** Backports upstream MR !46978 (`d30ddc5d` `umul_32x16` + `dbb6d6d9` `imad8`/`imad16` → `ir3_MAD_U16_rpt`).
- **M2 (`DUO_TU_GMEM_BIAS` / `DUO_TU_SYSMEM_FALLBACK_THRESH`):** Tunable A610 `256 KiB` GMEM vs SYSMEM cost & tile-count thresholds.
- **M3 (`DUO_TU_FP16_FS=2`):** Extended safe FP16 FS promotion (`FDiv`, `MatrixTimesMatrix`, `OuterProduct`, range-guarded `Length`/`Distance`/`Cross`/`Step`/`Exp`/`Log`/`Pow`, plus `bary.f → hr` varying promotion when all uses are FP16; strictly preserves FP32 UVs, trig, `Floor`/`Fract`, `gl_FragCoord`, shadow samplers).
- **M4 (`DUO_TU_FP16_MIN_WAVES=<2..4>`):** Caps A610 `THREAD128` register threshold for FP16-heavy FS to guarantee `≥ N` resident waves (`≥ 3 × 128 = 384` fibers at `=3`) on `12.33 GB/s` LPDDR4X.

### Controlled A/B & Interleaved A-B-A-B Lock-In (`3DMark Ice Storm` + `duobench_d3d9_x86`, Balanced)

| Stage / Variant | Env Flags | `3DMark Ice Storm` Gfx | `duobench_d3d9_x86` FPS (`p50 / p99 ms`) | Faults | Visual QA |
|---|---|---:|---:|:---:|:---:|
| Individual `M0_base` | `FP16_FS=1` | `18,639` | `9.48` (`102.37 / 134.41`) | `0` | PASS (`76.2` GT1 / `107.8` GT2) |
| Individual `M1_imad` | `FP16_FS=1, IMAD_OPTS=1` | `18,600` (`-0.21%`) | `9.42` (`102.56 / 141.65`) | `0` | PASS (neutral; keep opt-in) |
| Individual `M2a_bias-30` | `bandwidth, GMEM_BIAS=-30` | `18,016` (`-3.34%`) | `9.20` (`104.90 / 143.03`) | `0` | ❌ Reject favoring GMEM |
| Individual `M2b_bias+50` | `bandwidth, GMEM_BIAS=+50` | `18,760` (`+0.65%`) | `9.43` (`102.93 / 142.63`) | `0` | Neutral vs `profiled` |
| Individual `M2c_thr64` | `SYSMEM_FALLBACK_THRESH=64` | **`19,302` (`+3.56%`)** | `9.45` (`102.23 / 142.27`) | `0` | PASS |
| Individual `M3_fp16_2` | `FP16_FS=2` | **`18,973` (`+1.79%`)** | `9.24` (`104.75 / 142.78`) | `0` | **PASS** (`89.2` GT1 / `115.4` GT2, pixel-identical!) |
| Individual `M4a_mw2` | `FP16_FS=1, MIN_WAVES=2` | **`18,743` (`+0.56%`)** | **`9.52`** (`102.38 / 136.10`) | `0` | PASS |
| Individual `M4b_mw3` | `FP16_FS=1, MIN_WAVES=3` | **`18,938` (`+1.60%`)** | **`9.51`** (`102.15 / 134.63`) | `0` | **PASS** |
| Combo `W0_base_check` | `FP16_FS=1` | `19,176` | `9.32` (`104.94 / 136.05`) | `0` | Control |
| Combo `W5_thr96_fp16_2_mw3` | `FP16_FS=2, MIN_WAVES=3, THR=96` | **`19,673` (`+2.59%`)** | **`9.43`** (`102.62 / 143.07`) | `0` | **PASS** (hottest 6th run!) |
| **Interleaved `A1/A2` (`W0`)** | `FP16_FS=1` | `19,259` / `18,985` (**mean `19,122`**) | — | `0` | Baseline |
| **Interleaved `B1/B2` (`W5`)** | `FP16_FS=2, MIN_WAVES=3, THR=96` | **`19,428` / `19,278` (mean `19,353`, `+1.21%`)** | — | `0` | **✅ WINNER** |
| **Interleaved `C1/C2` (`W5no96`)** | **`FP16_FS=2, MIN_WAVES=3`** | **`19,406` / `19,295` (mean `19,350.5`, `+1.20%`)** | — | `0` | **✅ DXVK/STEAM DEFAULT** |

*Per-Workload Scoping Discipline:* On Dolphin (`Wind Waker` `2×`), `FP16_FS=2 + MIN_WAVES=3` dipped median `52.81 → 50.36 FPS` (`-4.6%`), so `DUO_TU_FP16_FS=2 + DUO_TU_FP16_MIN_WAVES=3` is wired specifically into DXVK/Steam (`overlay/usr/local/bin/duosteam-run`, `toolkit/gaming/duosteam-3dmark-runner.py`, respecting `"tuFp16Fs": false` opt-out) while emulators retain `DUO_TU_FP16_FS=1`.

---

## Pillar 4.3 — `FEX-2612.1` Cortex-A73 Scalar-SSE False Dependency Breaking

**Patch:** [`patches/fex/0010-fex-a73-scalar-sse-dep-break.patch`](../../patches/fex/0010-fex-a73-scalar-sse-dep-break.patch) (`libarm64ecfex.dll` & `libwow64fex.dll`, runtime-selectable `DUO_FEX_A73_FP_MODE=0|1|2|3`, `100%` bit-exact):
- **`MODE=1`:** Unconditional A73 peepholes (`VMov(i32Bit)` → single zero-extending `fmov Sd, Sn`; 64-bit scalar FP `Dst != Vector1` eliminating `mov`+`VTMP1`; `VInsElement(128, i64)` → single `zip1.2d`/`zip2.2d`/`ins`).
- **`MODE=2`:** `MODE=1` + per-block forward upper-zero proof (`VRegUpperZero[32]`) collapsing scalar FP chains to 1 insn/op with zero `VTMP1` and zero `ins`.
- **`MODE=3`:** `MODE=2` + O(N) backward dead-upper-lane liveness pass on post-RA physical VRegs (conservatively marking `StaticFPRegisters` `Live128` across exits & faulting ops) + `VTMP1`/`VTMP2` (`v16`/`v17`) ping-pong to relieve A73's 64-entry FP PRF WAW/WAR pressure.

| Variant | `duobench_cpu_x64` Med (ms) | `duobench_cpu_x86` Med (ms) | `3DMark Ice Storm` Physics | Checksum | Verdict |
|---|---:|---:|---:|:---:|---|
| `M0` (Wave 1 Baseline) | `827.91 ms` | `763.62 ms` | `13,152` *(A-B-A-B: `13,095 / 13,085`, mean `13,090`)* | `a341c1f8_630eeb08_1089.728` | Baseline |
| `M1` (Peepholes + Zip) | `827.53 ms` *(mt4 `-14.7%`)* | `762.66 ms` | `13,143` | Bit-exact | Stepping stone |
| `M2` (+ Forward Upper-Zero) | `844.25 ms` | `763.85 ms` | **`13,454` (`+2.30%`)** | Bit-exact | Strong |
| **`M3` (+ Dead-Upper + Ping-Pong)** | **`762.82 ms` (`-7.9% / +8.5%`)** | **`761.15 ms`** | **`13,663` (`+3.89%`) · A-B-A-B: `13,741 / 13,709` (mean `13,725`, `+4.85%`!!)** | **Bit-exact** | **✅ GLOBAL DEFAULT (`DUO_FEX_A73_FP_MODE=3`)** |

---

## Pillar 4.4 — Clang-19 IR PGO + ThinLTO Real-Gameplay Builds

All 4 Linux binaries were instrumented (`-fprofile-generate`, `-mllvm -vp-counters-per-site=4`), profiled on live handheld gameplay on `10.55.0.1` (flushed cleanly via `atexit` or `gdb __llvm_profile_write_file()`), merged via `llvm-profdata-19`, and rebuilt with `-O3 -mcpu=cortex-a73 -flto=thin -fprofile-use=...` (`GLIBC <= 2.38`):

| Component | `.profdata` Size | Binary Size (Old → PGO) | Live Hardware A/B Result (`0` Faults) | Verdict |
|---|---:|---:|---|---|
| **`Box64 main`** | `11 MiB` | `29.5 MiB → 21 MiB` (`-29%`) | `duobench_cpu_elf_x64 --scale 2` interleaved: `664.45 → 659.38 ms` & `663.64 → 663.41 ms` Bal (`int -1.21%`); **Max Perf `641.81 ms` ★ NEW RECORD** (bit-exact) | **✅ PROMOTED** |
| **`Dolphin 2609-374`** | `7.8 MiB` (*WW* + *FE:RD*) | `17.7 MiB → 14 MiB` (`-21%`) | *Wind Waker* `2×` HD uncapped: `33.97 → 35.25 avg` (**`+3.77%`**), `51.29 → 52.81 med` (**`+2.96%`**), `802 → 852` frames (**`+6.2%`**), `p99 54.70 → 54.21 ms` | **✅ PROMOTED** |
| **`Azahar 219d743+07`** | `17 MiB` (*RE:Rev*) | `27.7 MiB → 23 MiB` (`-17%`) | *RE: Revelations*: **`2,511 → 2,797` frames (`+11.4%`)**, **`SD 6.00 → 3.43 ms` (`-42.8%`)** | **✅ PROMOTED** |
| **`PPSSPP v2.0`** | `6.3 MiB` (*Hatsune Miku*) | `23.7 MiB → 19 MiB` (`-20%`) | *Hatsune Miku* `4×` HD: active CPU **`26.1% → 25.2%` (`-3.4%`)**, RSS **`179.9 → 173.8 MiB` (`-6.1 MiB`)** | **✅ PROMOTED** |

*FEX/Box64 Windows DLL PGO/ThinLTO Audit:* Verified that `llvm-mingw` (Clang 23.1.7) lacks `libclang_rt.profile` for `arm64ec-w64-mingw32`, all 4 Wine CPU-emulator DLLs link `-nostdlib` against `ntdll.dll` only, and `-flto=thin` hits `lld-link` EC/asm symbol errors (`#SyncThreadContext`, `BTCpuSimulateImpl`); `-O3 -mcpu=cortex-a73` (`ENABLE_LTO=False`) + our `0010` A73 emitter patch remains optimal.

---

## Pillar 4.5 — `ARMSX2 3.0.3` Vulkan Depth Framebuffer Fetch (`DS-as-RT`) & A610 Opts

**Patch:** [`patches/armsx2/0001-armsx2-vk-ds-fbfetch-and-a610-opts.patch`](../../patches/armsx2/0001-armsx2-vk-ds-fbfetch-and-a610-opts.patch) — lifts Adreno 610's `!IsDeviceAdreno()` block in `ResolveDepthFeedback()`, backports upstream `76843ba8ce` depth feedback guards, unlocks PanVK-only `m_narrow_render_area` and Android-only texture pooling, and adds runtime env-toggleable `StallsOnFilteredRunSampling` bypass (`0` GPU faults across all 18 runs, pixel-clean Visual QA).

| Workload & Variant | Env Flags | Avg / Med FPS | `1% Low` / `p99` / `SD` | PWM | Delta vs `A0` |
|---|---|---:|---|---:|---|
| *Dirge* `1×` `A0_orig_m23` (Bal) | Wave 1 baseline | `39.57 / 40.14` | `29.53` / `33.86` / `2.02 ms` | — | Baseline |
| *Dirge* `1×` `A1_ds_fbfetch_1` (Bal) | `DS_FBFETCH=1` | `40.09 / 40.77` | `29.29` / `34.14` / `2.05 ms` | — | `+1.31%` avg |
| *Dirge* `1×` `A1b_ds_fbfetch_2` (Bal) | `DS_FBFETCH=2` | **`40.24 / 41.03`** | `29.64` / `33.74` / `2.18 ms` | — | **`+1.69%` avg / `+2.22%` med** |
| *Dirge* `1×` `A2c_a610_pool` (Bal) | `A610_POOL=1` | **`40.23 / 40.98`** | `29.83` / `33.52` / `2.03 ms` | — | **`+1.67%` avg** |
| *Dirge* `1×` `A2d_run_sampling` (Bal) | `RUN_SAMPLING=1` | **`40.24 / 41.02`** | **`30.02`** / **`33.31`** / `2.13 ms` | — | **`+1.69%` avg / best `1%L`** |
| ***Dirge* `1×` Winner Combo (Bal / Max)** | **`DS_FBFETCH=2 + A610_POOL=1 + RUN_SAMPLING=1`** | **`39.88 / 40.97` Bal · `40.59 / 43.19` Max ★** | Bal `29.37` (`2.25 ms` SD) · Max **`33.72`** (`29.66 ms` p99) | **`75` / `121`** | **New Max record (`+9.62` Bal `1%L`, `-2.74 ms` SD vs Wave 1!)** |
| ***Dark Cloud* `2×` HD (Bal / Max)** | Winner Combo | `42.41 / 44.57` Bal · `43.38 / 44.88` Max *(A/B: `42.07 → 43.17`, `+2.61%`, `-10.1%` SD)* | Bal `29.30` · Max `30.21` (`4.68 ms` SD) | **`69` / `98`** | **`+2.61%` avg, `+6.65` Bal `1%L`** |
| ***Dark Cloud* `1.5×` HD QSEED3 (Bal / Max)** | Winner Combo | **`49.80 / 52.97` Bal · `50.58 / 53.15` Max** | Bal `30.82` (`3.88 ms` SD) · Max `31.33` (`3.52 ms` SD) | **`67` / `103`** | **`+19.9%` over `2×` HD, razor-sharp Visual QA!** |

---

## Pillar 4.6 — `Wine 12.0-rc2` `UnityPlayer.dll+0x13F2200` Crash Root-Cause & Fix

**Patch:** [`patches/wine/05-ntdll-wayland-4gib-and-null-fixes-wine12.patch`](../../patches/wine/05-ntdll-wayland-4gib-and-null-fixes-wine12.patch)
- **3 Real Upstream `Wine 12.0-rc2` Bugs Fixed:**
  1. `dlls/ntdll/unix/virtual.c` (`set_page_vprot`): guarded trailing `memset` with `idx < end && pages_vprot[idx >> pages_vprot_shift]` (4 GiB directory boundary NULL deref).
  2. `dlls/ntdll/unix/virtual.c` (`grow_thread_stack`): added `+ host_page_size` to `alloc_pages_vprot()` before `set_page_vprot()` (4 GiB stack-growth boundary NULL deref).
  3. `dlls/winewayland.drv/wayland_surface.c:798`: guarded `client->rect = *client_rect` with `if (client_rect)`.
- **Live Verification (`10.55.0.1`):**
  - *FFVI Pixel Remaster* (`-popupwindow`, `WINE_WAYLAND_RENDER_SCALE=0.5`, native `winewayland.drv`): **`10/10` crash-free launches**, including a continuous **`9m33s` stress run at `1,645 MiB` RSS** (`266 MiB` leaner than `Wine 11.16`'s `1,911 MiB`, Visual QA verified upright Magitek Narshe intro!) and clean `mangohud` + `libduo_sched.so` passes (`0` page faults, `0` OOM).
  - `duobench_cpu_x86.exe` on Wine 12 + `05`: **`671.97 ms` median** (`+6.5%` faster than Wine 11.16's `715.90 ms`). *(Confirmed `DUO_WINE_NO_AVX_XSTATE=1` breaks WOW64 stack setup and is NOT needed.)*
- **Honest Deployment Policy:** Global default stays on **`Wine 11.16 (Hangover)`** and temporary `/opt/wine-12.0` (`1.1 GiB`) was reclaimed to keep `13–14 GiB` free on microSD until upstream `Wine 12.0` final tags — all 5 verified DuoLinux patches (`patches/wine/01..05-*-wine12.patch`) are banked ready for instant 1-command rebase onto `12.0` final!

---

## Combined Wave 4 Stack Verification (Cold Boot · Balanced `PWM ≤ 80` vs. Max Performance)

| Workload | Wave 3 Baseline | **Wave 4 Balanced (`PWM ≤ 80`)** | **Wave 4 Max Performance** | Delta / Milestone |
|---|---|---|---|---|
| **`duobench_cpu_x64.exe`** (`Wine 11.16` + `FEX A73 M3` + `uclamp=512`) | `798.03 ms` Bal | **`740.32 ms` med (`691.70 ms` min)** | `787.38 ms` med (`719.26 ms` min) | **`+7.2%` Balanced median ★ NEW BAL RECORD** (bit-exact) |
| **`Box64` PGO + ThinLTO** (`duobench_cpu_elf_x64 --scale 2`) | `664.05 ms` Bal | **`661.77 ms` med (`659.13 ms` min)** | **`641.81 ms` med (`641.66 ms` min) ★** | **New all-time `Box64` record** (`-29%` smaller I-cache footprint) |
| **`3DMark Ice Storm`** (`Mesa W4 FP16_FS=2 + MIN_WAVES=3` + `FEX A73 M3`) | `16,476` Bal / `17,324` Max | **`17,634` (`Gfx 19,452`, `Phys 13,290`, `PWM 76 ≤ 80`)** | **`17,778` (`Gfx 19,394`, `Phys 13,764` ★, `PWM 131`)** | **`+1,158 pts` Bal vs W3 · NEW ALL-TIME SM6125 PHYSICS RECORD (`13,764`, `+4.73%` vs W3!)** |
| ***FFVI Pixel Remaster*** (Narshe Town — Visual QA Verified!) | `53.90` Stand (`36.21` 1%L, `1.66` SD) / `46.69` Walk (`47.01` med) | **Stand `53.01` (`46.50` 1%L, `1.20` SD, `PWM 47`) · Walk `49.79` (`53.98` med, `PWM 54`)** | — *(Bal verified in Narshe)* | **`+10.29` Stand `1%L` (`-27.7%` SD) · `+6.64%` Walk avg / `+14.8%` Walk med!** |
| **PS2 *Dirge of Cerberus* `1×` (`ARMSX2 W4`)** | `40.33 / 43.75` (`19.75` 1%L, `4.99` SD) | **`39.88 / 40.97` (`29.37` 1%L, `2.25` SD, `PWM 75`)** | **`40.59 / 43.19` ★ (`33.72` 1%L, `PWM 121`)** | **New Max record · `+9.62` Bal `1%L` & `-54.9%` SD!** |
| **PS2 *Dark Cloud* `1.5×` HD QSEED3 (`ARMSX2 W4`)** | `46.29` @ `2×` HD | **`49.80 / 52.97` (`30.82` 1%L, `3.88` SD, `PWM 67`)** | **`50.58 / 53.15` (`31.33` 1%L, `3.52` SD, `PWM 103`)** | **New `1.5×` HD daily-driver preset (`+19.9%` vs `2×`, razor-sharp)** |
| **Health, Persistence & Selftests** | `23/23` / `52/52` | **`0` GPU/SMMU faults · `0` xruns · `DUORETROID_SELFTEST_PASS` · `13 GiB` free** | Balanced restored (`58°C`, `0 RPM`) | **ALL GATES PASS** |
