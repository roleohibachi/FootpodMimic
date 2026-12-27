#!/bin/bash
set -eu
export PATH=/tmp/footpod-nrf-venv/bin:$PATH
export ZEPHYR_TOOLCHAIN_VARIANT=zephyr
export ZEPHYR_SDK_INSTALL_DIR=/tmp/zephyr-sdk-0.17.4
dir="$PWD/nrf52840-test"
build=/tmp/footpod-mdk-"$1"
cd /tmp/footpod-nrf-sdk
conf=()
if [ "$1" = bench ]; then conf+=("-DEXTRA_CONF_FILE=$dir/bench.conf"); fi
west build --no-sysbuild -b nrf52840_mdk_usb_dongle/nrf52840 -d "$build" "$dir" -- "${conf[@]}" > "$build.log" 2>&1 || { grep -iE 'warning:|error:|fatal:|undefined reference|FAILED:' "$build.log" | cut -c1-230 | head -35; tail -24 "$build.log" | cut -c1-240; exit 1; }
tail -10 "$build.log"
python3 "$dir/tools/check_uf2.py" "$build"
