# Upstream-Ready Patch Bundles (`patches/upstream-ready/`)

All bundles below are cleanly separated, hardware-verified on the **Retroid Pocket Duo Lite (`SM6125`)**, and staged locally with **`[OWNER-SOB-REQUIRED]`** checklists. Nothing is automatically sent upstream — add your real `Signed-off-by: Name <email>` (DCO) before opening MRs/PRs or running `git send-email`.

| # | Bundle | Target Project | Summary & Impact |
|---|---|---|---|
| `01` | [01-sm6125-interconnect-venus/](01-sm6125-interconnect-venus/0000-cover-letter.txt) | `linux-arm-msm` / `linux-media` | `11` kernel patches: SM6125 ICC provider, BWMONv4/SDHC ICC, Venus AR50 + encoder buffer fix (`checkpatch.pl` 0 err/warn) |
| `02` | [02-asoc-aw88166-lpass/](02-asoc-aw88166-lpass/0000-cover-letter.txt) | `alsa-devel` / `linux-arm-msm` | `3` kernel patches: `aw88166` stop fault mask (`0x480a`), `q6asm` POPP gain RFC, `lpass-tx-macro` VA-DMIC RFC |
| `03` | [03-power-display-and-board/](03-power-display-and-board/0000-cover-letter.txt) | `linux-pm` / `dri-devel` | `5` kernel patches: `qcom_smbx` charge limits, Duo Lite TRNG/DMIC DT, DPU SmartDMA/backlight/clock RFCs |
| `04` | [04-mesa-25.0.7-a610/](04-mesa-25.0.7-a610/0000-cover-letter.txt) | Mesa / Freedreno *(archived `25.0.7`)* | Original `25.0.7` Adreno 610 split & magic regs (superseded by `07-mesa-26.3.2-a610/`) |
| `05` | [05-rocknix-report/](05-rocknix-report/0000-rocknix-7.2.11-report.txt) | ROCKNIX Discord / PR | `7.2.11` rebase & `0032` conflict report |
| `06` | [06-wifi-ath10k-wcn3990/](06-wifi-ath10k-wcn3990/0000-cover-letter.txt) | `ath10k` / `linux-wireless` | Skip `ath10k_hwmon` on `WCN3990` (cures 5.2 s stall -> 25 ms) |
| `07` | [07-mesa-26.3.2-a610/](07-mesa-26.3.2-a610/0000-cover-letter.txt) | **Mesa / Turnip (`mesa/mesa`)** | **`tu_bo_unmap` cached BO fix** (32-bit Wine `<4 GiB` `VK_EXT_map_memory_placed`) + A610 CS wave quirk + LRZ fast-clear/feedback/dir-tracking |
| `08` | [08-dxvk-util-env-truncation/](08-dxvk-util-env-truncation/0000-cover-letter.txt) | **DXVK (`doitsujin/dxvk`)** | **Dynamic `GetEnvironmentVariableW` buffer** fixing silent 260-char `DXVK_CONFIG` truncation (still broken in `v3.2.1`!) |
| `09` | [09-vkd3d-proton-non-coherent-writeback/](09-vkd3d-proton-non-coherent-writeback/0000-cover-letter.txt) | **vkd3d-proton** | **Non-coherent `HOST_CACHED` `WRITE_BACK`/`READBACK` heaps** with explicit invalidate/flush (**`8.1–12.3×` faster** on Adreno 610 UMA, `0` mismatches!) |
| `10` | [10-inputplumber-zero-idle-and-v086-hide-fix/](10-inputplumber-zero-idle-and-v086-hide-fix/0000-cover-letter.txt) | **InputPlumber (`ShadowBlip/InputPlumber`)** | **`v0.86.0` `HIDE_DEVICES_FROM_ROOT=1` parent-resolution fix** (`0` errors) + **`AsyncFd` epoll `0.00 ctx/s` idle** (`451.2 -> 0.00 ctx/s`) + axis-to-wheel |
| `11` | [11-sm6125-738-venus-fastrpc-and-hexagonrpcd/](11-sm6125-738-venus-fastrpc-and-hexagonrpcd/0000-cover-letter.txt) | **`linux-msm/hexagonrpc` / ROCKNIX / `linux-arm-msm`** | **SM6125 ADSP FastRPC `compute-cb@3` DT node** + **`hexagonrpcd` `QMI8658` persist sensor mappings** (unlocks live 9-axis `QMI8658`+`QMC6308` IMU) + Linux `7.3` Venus `sm6125_res` note |

See [`docs/UPSTREAM.md`](../../docs/UPSTREAM.md) for full upstream triage and DCO guidelines.
