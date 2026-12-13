#!/usr/bin/env bash
# Idempotently prepares the HexagonFS root directory for SM6125 Retroid Pocket Duo Lite
# ADSP SensorsPD (QMI8658 6-axis IMU + QMC6308 mag) without mutating Android persist or dsp_a.
set -euo pipefail

HEXAGONFS_ROOT="${1:-/opt/duo-imu/hexagonfs}"
PERSIST_MNT="${PERSIST_MNT:-/mnt/persist}"
DSP_MNT="${DSP_MNT:-/mnt/dsp}"
VENDOR_SNS="/opt/duo-imu/vendor-sensors"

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
