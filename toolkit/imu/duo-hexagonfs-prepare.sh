#!/usr/bin/env bash
# Idempotently prepares the HexagonFS root directory for SM6125 Retroid Pocket Duo Lite
# ADSP SensorsPD (QMI8658 6-axis IMU + QMC6308 mag) without mutating Android persist or dsp_a.
set -euo pipefail

HEXAGONFS_ROOT="${1:-/opt/duo-imu/hexagonfs}"
PERSIST_MNT="${PERSIST_MNT:-/mnt/persist}"
DSP_MNT="${DSP_MNT:-/mnt/dsp}"
VENDOR_SNS="/opt/duo-imu/vendor-sensors"

# Populate /opt/duo-imu/vendor-sensors strictly read-only from the device's own
# Android super/vendor_{a,b} partition if absent (public DuoLinux images do not
# redistribute proprietary Qualcomm/Android vendor sensor JSON files).
populate_vendor_sensors_ro() {
    if [ -d "$VENDOR_SNS/config" ] && [ -f "$VENDOR_SNS/sns_reg_config" ]; then
        return 0
    fi

    # 1. Check already-mounted vendor paths first
    for mnt in /mnt/vendor /vendor; do
        if [ -d "$mnt/etc/sensors/config" ] && [ -f "$mnt/etc/sensors/sns_reg_config" ]; then
            mkdir -p "$VENDOR_SNS"
            cp -a "$mnt/etc/sensors/config" "$VENDOR_SNS/"
            cp -a "$mnt/etc/sensors/sns_reg_config" "$VENDOR_SNS/"
            return 0
        fi
    done

    # 2. Parse Android LP dynamic partition metadata read-only from super (mmcblk1p86)
    local super_dev=""
    for cand in /dev/disk/by-partlabel/super /dev/mmcblk1p86; do
        [ -b "$cand" ] && { super_dev="$cand"; break; }
    done
    [ -n "$super_dev" ] || return 0
    command -v python3 >/dev/null 2>&1 || return 0
    command -v losetup >/dev/null 2>&1 || return 0

    local extent_info
    extent_info="$(python3 - "$super_dev" <<'PY' 2>/dev/null || true
import struct, sys

path = sys.argv[1]
with open(path, "rb") as f:
    for geom_off in (4096, 8192):
        f.seek(geom_off)
        g = f.read(64)
        if len(g) < 64:
            continue
        magic = struct.unpack_from("<I", g, 0)[0]
        if magic != 0x616c4467:
            continue
        meta_off = 12288
        f.seek(meta_off)
        h = f.read(256)
        if len(h) < 104 or struct.unpack_from("<I", h, 0)[0] != 0x414C5030:
            continue
        hdr_size = struct.unpack_from("<I", h, 8)[0]
        part_off, part_n, part_sz = struct.unpack_from("<III", h, 80)
        ext_off, ext_n, ext_sz = struct.unpack_from("<III", h, 92)
        f.seek(meta_off + hdr_size + part_off)
        pbuf = f.read(part_n * part_sz)
        f.seek(meta_off + hdr_size + ext_off)
        ebuf = f.read(ext_n * ext_sz)
        for target in ("vendor_a", "vendor_b"):
            for i in range(part_n):
                p = pbuf[i*part_sz:(i+1)*part_sz]
                name = p[:36].split(b"\x00", 1)[0].decode("ascii", "replace")
                if name != target:
                    continue
                _, first_ext, num_ext, _ = struct.unpack_from("<IIII", p, 36)
                if num_ext != 1:
                    continue
                e = ebuf[first_ext*ext_sz:(first_ext+1)*ext_sz]
                num_sec, ttype, target_data, _ = struct.unpack_from("<QIQI", e, 0)
                if ttype != 0 or num_sec == 0:
                    continue
                off_bytes = target_data * 512
                size_bytes = num_sec * 512
                f.seek(off_bytes + 1080)
                ext_magic = struct.unpack_from("<H", f.read(2), 0)[0]
                if ext_magic == 0xEF53:
                    print(f"{off_bytes} {size_bytes}")
                    raise SystemExit(0)
        break
PY
)"
    [ -n "$extent_info" ] || return 0
    local off_bytes size_bytes
    read -r off_bytes size_bytes <<< "$extent_info"
    [ -n "$off_bytes" ] && [ -n "$size_bytes" ] || return 0

    (
        local tmp_mnt loop_dev=""
        tmp_mnt="$(mktemp -d /run/duo-vendor-ro.XXXXXX)"
        cleanup_ro() {
            umount "$tmp_mnt" 2>/dev/null || true
            [ -n "$loop_dev" ] && losetup -d "$loop_dev" 2>/dev/null || true
            rmdir "$tmp_mnt" 2>/dev/null || true
        }
        trap cleanup_ro EXIT
        loop_dev="$(losetup --read-only --find --show -o "$off_bytes" --sizelimit "$size_bytes" "$super_dev")"
        if mount -t ext4 -o ro,noatime,noload "$loop_dev" "$tmp_mnt" 2>/dev/null \
           || mount -t ext4 -o ro,noatime "$loop_dev" "$tmp_mnt" 2>/dev/null; then
            if [ -d "$tmp_mnt/etc/sensors/config" ] && [ -f "$tmp_mnt/etc/sensors/sns_reg_config" ]; then
                mkdir -p "$VENDOR_SNS"
                cp -a "$tmp_mnt/etc/sensors/config" "$VENDOR_SNS/"
                cp -a "$tmp_mnt/etc/sensors/sns_reg_config" "$VENDOR_SNS/"
                echo "Extracted device-local vendor sensor configs read-only from $super_dev -> $VENDOR_SNS"
            fi
        fi
    ) || true
}

populate_vendor_sensors_ro

if ! mountpoint -q "$PERSIST_MNT"; then
    PERSIST_DEV=""
    for cand in /dev/disk/by-partlabel/persist /dev/mmcblk1p9; do
        [ -b "$cand" ] && { PERSIST_DEV="$cand"; break; }
    done
    if [ -n "$PERSIST_DEV" ]; then
        EXISTING="$(findmnt -rn -S "$PERSIST_DEV" -o TARGET | head -n 1 || true)"
        if [ -n "$EXISTING" ]; then
            PERSIST_MNT="$EXISTING"
        else
            mkdir -p "$PERSIST_MNT"
            mount -o ro,noatime,noload "$PERSIST_DEV" "$PERSIST_MNT" || mount -o ro,noatime "$PERSIST_DEV" "$PERSIST_MNT"
        fi
    fi
fi

if ! mountpoint -q "$DSP_MNT"; then
    DSP_DEV=""
    for cand in /dev/disk/by-partlabel/dsp_a /dev/mmcblk1p46; do
        [ -b "$cand" ] && { DSP_DEV="$cand"; break; }
    done
    if [ -n "$DSP_DEV" ]; then
        EXISTING="$(findmnt -rn -S "$DSP_DEV" -o TARGET | head -n 1 || true)"
        if [ -n "$EXISTING" ]; then
            DSP_MNT="$EXISTING"
        else
            mkdir -p "$DSP_MNT"
            mount -o ro,noatime,noload "$DSP_DEV" "$DSP_MNT" || mount -o ro,noatime "$DSP_DEV" "$DSP_MNT"
        fi
    fi
fi

mkdir -p "$HEXAGONFS_ROOT/sensors" "$HEXAGONFS_ROOT/dsp" "$HEXAGONFS_ROOT/acdb"

if [ -d "$PERSIST_MNT/sensors/registry/registry" ]; then
    ln -sfn "$PERSIST_MNT/sensors/registry/registry" "$HEXAGONFS_ROOT/sensors/registry"
fi

for f in acc_gyro_regdata.txt qmi8658_coid.txt qmi8658_usid.txt sensors_list.txt sensors_settings; do
    if [ -f "$PERSIST_MNT/sensors/$f" ]; then
        ln -sfn "$PERSIST_MNT/sensors/$f" "$HEXAGONFS_ROOT/sensors/$f"
    fi
done
if [ -f "$PERSIST_MNT/sensors/registry/sns_reg_version" ]; then
    ln -sfn "$PERSIST_MNT/sensors/registry/sns_reg_version" "$HEXAGONFS_ROOT/sensors/sns_reg_version"
fi

if [ -d "$VENDOR_SNS/config" ]; then
    rm -rf "$HEXAGONFS_ROOT/sensors/config"
    ln -sfn "$VENDOR_SNS/config" "$HEXAGONFS_ROOT/sensors/config"
else
    mkdir -p "$HEXAGONFS_ROOT/sensors/config"
fi

if [ -f "$VENDOR_SNS/sns_reg_config" ]; then
    ln -sfn "$VENDOR_SNS/sns_reg_config" "$HEXAGONFS_ROOT/sensors/sns_reg.conf"
fi

if [ -d "$DSP_MNT/adsp" ]; then
    ln -sfn "$DSP_MNT/adsp" "$HEXAGONFS_ROOT/dsp/adsp"
fi

rm -rf "$HEXAGONFS_ROOT/socinfo"
mkdir -p "$HEXAGONFS_ROOT/socinfo"
printf 'IDP\n' > "$HEXAGONFS_ROOT/socinfo/hw_platform"
printf '467\n' > "$HEXAGONFS_ROOT/socinfo/soc_id"
printf '1.0\n' > "$HEXAGONFS_ROOT/socinfo/revision"
printf 'Unknown\n' > "$HEXAGONFS_ROOT/socinfo/platform_subtype"
printf '0\n' > "$HEXAGONFS_ROOT/socinfo/platform_subtype_id"
printf '65536\n' > "$HEXAGONFS_ROOT/socinfo/platform_version"
printf 'Snapdragon\n' > "$HEXAGONFS_ROOT/socinfo/family"
printf 'Retroid Pocket Duo Lite\n' > "$HEXAGONFS_ROOT/socinfo/machine"

echo "HexagonFS prepared at $HEXAGONFS_ROOT (persist=$PERSIST_MNT, dsp=$DSP_MNT)"
