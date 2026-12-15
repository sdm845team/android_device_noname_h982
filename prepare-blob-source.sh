#!/bin/bash
#
# SPDX-FileCopyrightText: 2026 The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#
# Builds one directory that extract-files.py can read, by symlinking every
# file in proprietary-files.txt from the origin its section header names
# ("# ... - from BSP|Mi8937|stock"). Override the origins with:
#   H982_BSP_OUT     Q BSP product out dir (has vendor/)
#   H982_MI8937      Mi-Thorium vendor/xiaomi/Mi8937 proprietary dir
#   H982_STOCK       stock firmware dump (has system/)
#
# Usage: ./prepare-blob-source.sh <empty-dir> && ./extract-files.py <empty-dir>

set -euo pipefail

MY_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DST="${1:?usage: $0 <dir>}"

BSP="${H982_BSP_OUT:-/8953-BSP/out/target/product/msm8937_64}"
MI8937="${H982_MI8937:-/8953-BSP/1_LOS/reference/vendor/xiaomi/Mi8937/proprietary}"
STOCK="${H982_STOCK:-$HOME/android/LOS-24.0/2_BOOTLEG_STOCK/w2019-handoff}"

mkdir -p "$DST"
origin=
missing=0
while IFS= read -r line; do
    case "$line" in
        "#"*" - from "*) origin="${line##* - from }"; continue ;;
        "#"*|"") continue ;;
    esac
    src="${line#-}"
    src="${src%%;*}"
    src="${src%%|*}"
    src="${src%%:*}"
    case "$origin" in
        BSP) root="$BSP" ;;
        Mi8937) root="$MI8937" ;;
        stock) root="$STOCK" ;;
        *) echo "no origin for $src" >&2; exit 1 ;;
    esac
    if [ ! -f "$root/$src" ]; then
        echo "missing: $root/$src" >&2
        missing=$((missing + 1))
        continue
    fi
    mkdir -p "$DST/$(dirname "$src")"
    ln -sfn "$root/$src" "$DST/$src"
done < "$MY_DIR/proprietary-files.txt"

[ "$missing" -eq 0 ] || { echo "$missing file(s) missing" >&2; exit 1; }
echo "prepared $DST"
