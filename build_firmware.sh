#!/usr/bin/env bash
# Builds the initiator (DK) and reflector (Tag) firmware and copies the images into firmware_binaries/.
# Usage: ./build_firmware.sh [initiator|reflector]   (no argument builds both)
# NCS_DIR can point at another SDK install: NCS_DIR=~/ncs/v3.5.0-preview5 ./build_firmware.sh
set -euo pipefail

REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
NCS_VERSION="v3.5.0-preview5"
NCS_DIR="${NCS_DIR:-$HOME/ncs/$NCS_VERSION}"
OUT="$REPO/firmware_binaries"

build() { # <source dir> <board> <output name>
  echo "=== Building $1 for $2"
  nrfutil sdk-manager toolchain launch --ncs-version="$NCS_VERSION" --chdir "$NCS_DIR" -- \
    west build --sysbuild -b "$2" -d "$REPO/$1/build" "$REPO/$1"
  mkdir -p "$OUT"
  cp "$REPO/$1/build/$1/zephyr/zephyr.hex" "$OUT/$3"
  echo "=== Wrote firmware_binaries/$3"
}

target="${1:-all}"
case "$target" in
  all|initiator) build initiator_source nrf54l15dk/nrf54l15/cpuapp initiator_nrf54l15dk.hex ;;&
  all|reflector) build reflector_source nrf54l15tag/nrf54l15/cpuapp reflector_nrf54l15tag.hex ;;
  initiator) ;;
  *) echo "Usage: $0 [initiator|reflector]" >&2; exit 1 ;;
esac
