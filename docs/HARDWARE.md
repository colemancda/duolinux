# Hardware — Duo Lite

The Lite is **not** the flagship Duo. It is a Qualcomm **QCS6125 / SM6125** device (Snapdragon
662-class, "bengal" family), and the Linux board support comes from ROCKNIX's SM6115 device port.

| | |
|---|---|
| SoC | Qualcomm QCS6125 / SM6125, 4×Cortex-A73 + 4×Cortex-A53 |
| GPU | Adreno 610 (A610 zap shader `qcom/sm6125/a610_zap.mbn`) |
| RAM | 4 GB or 6 GB LPDDR4X |
| Storage | 64 GB or 128 GB eMMC + microSD |
| Top panel | 5.5" 1920×1080 LCD 60 Hz, Himax HX83112A, portrait-native, `rotation = <270>` |
| Bottom panel | 4.2" 1280×960 LCD 60 Hz, behind the WL818S MIPI bridge |
| Touch (top) | Himax HX83112A over SPI, 1080×1920 |
| Touch (bottom) | Focaltech FT5452 over I2C, 1280×960 |
| Wi-Fi | WCN3990 (ath10k), board data `ath10k/WCN3990/hw1.0/retroid-duolite/` |
| Bluetooth | WCN3950 (`qcom,wcn3950-bt`, firmware `retroid-duolite/cmnv13.bin`) |
| Audio | QRB4210 sound card, LPASS RX/TX/VA macros, WCD9370 codec over SoundWire, 2× AW88166 amps |
| Power | 6000 mAh, PMI632 + charger, battery OCV table in the DTS |
| Cooling | PWM fan with thermal trips from 45 °C |
| Input | RSInput UART gamepad, volume key, hall lid sensor |
| Motion (IMU) | **LIVE 9-Axis Unlocked + Cemuhook DSU:** **QST `QMI8658`** 6-axis Accel+Gyro (`18.8–20 Hz` live / `5–400 Hz` HW) + **QST `QMC6308`** 3-axis Magnetometer (`~10 Hz`) over `7.3.8` ADSP FastRPC (`0123`, `QUPV3_1_SE2` TrustZone-owned) + `hexagonrpcd` (`0.00 ctx/s` idle) + `libssc` + zero-idle `duo-imu-bridge` (`127.0.0.1:26760` DSU + `uinput`, wired into Dolphin & Azahar) |
| USB | USB-C 3.1 with DisplayPort alt mode (SM6125 DP controller) |

## Device tree facts

From ROCKNIX `projects/ROCKNIX/devices/SM6115/linux/dts/qcom/sm6125-retroid-pocket-duo-lite.dts`:

```dts
model = "Retroid Pocket Duo Lite";
compatible = "retroidpocket,duolite", "qcom,sm6125";
```

- `panel` compatible `retroidpocket,duolite-hx83112a`, `rotation = <270>`
- `panel-bottom` compatible `retroidpocket,duolite-bottom-panel`, with `panel_backlight`
  compatible `retroidpocket,wl818s`
- `touchscreen@48` compatible `himax,hx83112a`, 1080×1920
- `touchscreen@38` compatible `focaltech,ft5452`, 1280×960
- `wifi@c800000` compatible `qcom,wcn3990-wifi`, `firmware-name = "retroid-duolite"`
- `bluetooth` compatible `qcom,wcn3950-bt`, `firmware-name = "retroid-duolite/cmnv13.bin"`
- `sound` compatible `qcom,qrb4210-rb2-sndcard`, model `RetroidPocketDuoLite`
- `remoteproc_adsp` firmware `qcom/sm6125/adsp.mbn`
- `gpu_zap_shader` firmware `qcom/sm6125/a610_zap.mbn`
- `fan` PWM + tach on GPIO 0, cooling levels 0…191

## Firmware layout

The nightly's `SYSTEM` squashfs contains a kernel-overlay firmware tree. `duo fetch` extracts it and
the Debian rootfs installs it under `/usr/lib/firmware`:

```
ath10k/WCN3990/hw1.0/retroid-duolite/{board-2.bin,firmware-5.bin}
qca/cmbtfw13.tlv, cmnv13.bin...
qcom/sm6125/adsp.mbn, adspr.jsn, adsps.jsn, adspua.jsn
qcom/sm6125/modem.mbn
qcom/sm6125/aw883xx_acf.bin
qcom/sm6125/a610_zap.mbn
qcom/a630_sqe.fw
qcom/sm6125/venus.mdt (+ venus.b00..b04; AR50 firmware)
Himax_firmware.bin
```

The exact `retroid-duolite` board directory is why generic `firmware-atheros` alone is not enough;
the build copies the nightly's files and also installs Debian's `firmware-atheros` as a fallback.

## Display notes

Both panels are on the MSM DRM card: **`DSI-1`** (top 5.5" 1080×1920 portrait panel, rotated 270° to `1920×1080` landscape) and **`DP-1`** (bottom 4.2" `1280×960` landscape panel behind the WL818S bridge). On the current KDE Plasma 6 Wayland stack, display orientation, touchscreen mapping, and KWin window rules are managed by `kwin_wayland` (`0.00%` direct-scanout overhead for full-screen top-panel apps) and DuoStack (`DuoLite Control` / `duo-backkey.service`), replacing the early Sway + `duo-layout` prototype.

## Speakers: AW88166 volume control

Two Awinic **AW88166** class-D amplifiers sit at i2c 0x34 (SPK_R) and 0x35 (SPK_L), driven by
`sound/soc/codecs/aw88166.c`, fed from `MM1 -> PRI_MI2S_RX`. The board firmware is
`qcom/sm6125/aw883xx_acf.bin`.

### The register

Register `05` (`SYSCTRL2`) bits `[9:0]` are an **attenuation counter** in 0.125 dB steps:
`0` is the loudest the chip can go, `1023` is silence. The ACF profile supplies this board's own
default; measured on the live device it is **12**, i.e. -1.5 dB.

### Why 100 % was effectively silent

The vendor driver computes

```c
real_value = min(control + init_volume, 1023);
```

so the ALSA control *adds attenuation*: `0` is the profile default (loud) and `1023` is mute.
Every consumer of an ALSA playback control assumes the opposite, and PipeWire maps 100 % onto the
control maximum — so "100 %" wrote 1023 and **muted** the amplifier. The measured register read
`0x83FF`, i.e. field 1023, exactly the mute value.

This is a polarity bug, not a level bug.

### Fix

`toolkit/kernel/fix-aw88166-volume-v3.sh` inverts the control across the whole hardware range and
makes the loudest reachable setting the profile's own default, so 0 dB stays unreachable:

| Control | Attenuation | Level |
|---|---|---|
| 0 | 1023 | silence |
| 256 | 770 | |
| 512 | 517 | about half way |
| 767 | 265 | |
| 1023 | 11 | the vendor's design point (-1.4 dB) |

All five rows are measured on the device, not predicted, by driving the control
through `alsactl` and reading register 05 from both amps. The ACF blob agrees:
all three of its register sections set register 05 to `0x800B`.

**Status (2026-12-10): Solved in production.** The early "too quiet" defect was traced to missing Q6DSP `POPP VOL_CTRL` gain and the stock `0x800B` ACF attenuation. Production fixes:
- Kernel patch [`0080`](../kernel/patches/7.2.11/0080-ASoC-qcom-qdsp6-q6asm-add-POPP-VOL_CTRL-gain-params.patch) restores in-band Q6DSP `POPP VOL_CTRL` gain (`popp_topo=0x10be4`, `vol_gain=0xffff`, `ch_gain=0x4500`).
- Local `aw883xx_acf.bin` attenuation lowered from `0x800B` to `0x8001` (`-0.125 dB` via [`patch-aw88166-acf-vol0.py`](../toolkit/apps/patch-aw88166-acf-vol0.py)).
- Native PipeWire C `bq_highpass` (`180 Hz`) + `bq_peaking` DSP filter chain in [`90-duo-loudness.conf`](../out/device-config/home-duo-pipewire/90-duo-loudness.conf) (with WirePlumber soft-mixer) delivers full speaker output with `0` clipping (`+3.87 dB` broadband RMS lift). See [SPEAKERS-NEXT.md](SPEAKERS-NEXT.md) and [benchmarks/AUDIO-AND-DMIC.md](benchmarks/AUDIO-AND-DMIC.md).

Mute, fade-in and fade-out keep their upstream attenuation semantics: the conversion happens only at
the ALSA control boundary. An earlier attempt (`fix-aw88166-volume-v2.sh`) put the mapping inside
`aw_dev_set_volume()`, which `fade_out()` calls with `MUTE_VOL` (1023) — that turned "mute" into the
loudest value. That kernel was installed for a short while and is superseded.

0 dB would be roughly 2 W into 8 Ω; the mapping never allows it.

### Notes

- The register is readable at `/sys/kernel/debug/regmap/0-003{4,5}/registers` and read-only there.
- `amixer sget`/`cget` **by name can abort**; `amixer -D hw:0 controls` lists controls and
  `amixer -D hw:0 cset numid=N` sets them.
- `pa stop check fail:0x0330` is **solved** by kernel patch [`0089`](../kernel/patches/7.2.11/0089-ASoC-codecs-aw88166-check-fault-bits-on-stop.patch), which checks only genuine stop-time fault bits (`OTHS | OCDS | BSTOCS | UVLS`) once BCLK/WCLK stop on `POST_PMD` (`0` errors in `dmesg`).
- PipeWire exposes the sink correctly as "Built-in Audio Speaker Playback".

## Microphone

**Solved in production (`0081` + `0091` + `52-duo-mic-s16.conf`).** Built-in DMIC2 works out of the box via sibling `va-macro` clock bring-up ([`0081`](../kernel/patches/7.2.11/0081-ASoC-codecs-lpass-tx-macro-enable-VA-DMIC-clock-on-S.patch)), DT `VA_DMIC` sample-rate/clock configuration ([`0091`](../kernel/patches/7.2.11/0091-arm64-dts-qcom-sm6125-duo-lite-set-VA-DMIC-rate-and-.patch)), forced `S16LE` capture format ([`52-duo-mic-s16.conf`](../out/device-config/etc-wireplumber/52-duo-mic-s16.conf)), and `TX_DEC0 Volume = 120` (`+36 dB`). See [MICROPHONE.md](MICROPHONE.md) and [benchmarks/AUDIO-AND-DMIC.md](benchmarks/AUDIO-AND-DMIC.md).

## Motion Sensors (9-Axis IMU — QST `QMI8658` + `QMC6308` — UNLOCKED)

**Status (`2026-12-12`, Wave 3): LIVE 9-AXIS HARDWARE UNLOCKED** via `7.3.8` ADSP FastRPC ([`0123`](../kernel/patches/7.3.8/0123-arm64-dts-qcom-sm6125-enable-adsp-fastrpc-and-compute-cb.patch), `/dev/fastrpc-adsp`, IOMMU SIDs `0x43`/`0x44`) + patched `hexagonrpcd` ([`patches/hexagonrpcd/0001-*.patch`](../patches/hexagonrpcd/0001-rpcd_builder-map-SM6125-QMI8658-persist-sensor-files.patch)) + `libssc v0.4.4` + [`toolkit/imu/`](../toolkit/imu/):

- **6-Axis Accel + Gyro:** **QST `QMI8658`** (`20.0 Hz` live stream, `Z = +9.67 m/s²`, `5–400 Hz` HW ODR, mounting matrix `x = +y, y = +x, z = -z`, TrustZone ADSP-owned `QUPV3_1_SE2` `0x04c88000` with ADSP NPA power rails)
- **3-Axis Magnetometer (Bonus):** **QST `QMC6308`** (`~10.0 Hz` live Earth geomagnetic vector: `25.5, -89.1, -78.0 μT`)
- **Services & Overhead:** `hexagonrpcd-adsp-sensors.service` (`enabled` + `active`, **`0.00 ctx/s` / `0.00% CPU`**, `480 KiB` RSS at idle, `0` SMMU/ADSP faults); `duo-imu-bridge.service` (`enabled` + `active` on Cortex-A53 `0-3`, **`0.00 ctx/s` idle**, `3.1 MiB` RSS, built-in **Cemuhook DSU v1001 UDP server** on `127.0.0.1:26760` + `uinput` `Retroid Pocket Duo Lite IMU`, auto-closing sensors 5 s after client disconnect, pre-wired into **Dolphin** `DSUClient.ini` and **Azahar** `engine:cemuhookudp`). See [benchmarks/wave4_full_system_power_thermal_matrix.md](benchmarks/wave4_full_system_power_thermal_matrix.md#5-daily-driver-polish-zero-idle-cemuhook-dsu-imu--dp-1-single-screen-dram-a-b-a-2026-12-16) and [benchmarks/upstream_oss_wave3_and_batch_a_matrix.md](benchmarks/upstream_oss_wave3_and_batch_a_matrix.md).
- **3.5 mm Headset Jack (`wcd937x` SoundWire):** Verified on `7.3.8` — both RX/TX SoundWire slaves `Attached`, `a470000.soundwire` `power/control=on`, `/dev/input/event8` jack registered, **`25/25`** UCM2 `HiFi` controls & PipeWire `[Out] Headphones` / `[In] Headset` routes active (`0` errors; physical plug-in awaits manual TRRS/TRS insertion test).

## Sources

- ROCKNIX device port: <https://github.com/ROCKNIX/distribution/tree/next/projects/ROCKNIX/devices/SM6115>
- Nightly used: `ROCKNIX-SM6115.aarch64-20261029` (kernel 7.2.0)
- ABL: `ROCKNIX/abl` release v1.2 (`abl_signed-SM6115.elf`)
- Kernel patches: `projects/ROCKNIX/devices/SM6115/patches/linux/*.patch`
