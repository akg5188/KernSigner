#!/usr/bin/env bash
# Rebuild the current pinned Wave43 v0.0.7 firmware (commit 63d504ebf3797b541a42f020fe8005ac73d72450)
# without modifying the active checkout.
set -euo pipefail

SOURCE_COMMIT=63d504ebf3797b541a42f020fe8005ac73d72450
IDF_COMMIT=735507283d5b2f9fb363a1901172dbd9e847945d
TOOLCHAIN_VERSION=esp-14.2.0_20260121

repo=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
output=${1:-"$repo/build_wave_43_current_repro"}
case "$output" in
  /*|[A-Za-z]:/*|[A-Za-z]:\\*) ;;
  *) output="$repo/$output" ;;
esac
source_dir="$output/source"

if [ -e "$output" ]; then
  echo "Output already exists: $output (choose a new directory)" >&2
  exit 1
fi

if ! git -C "$repo" cat-file -e "$SOURCE_COMMIT^{commit}" 2>/dev/null; then
  echo "Fetching pinned source commit $SOURCE_COMMIT..." >&2
  git -C "$repo" fetch --no-tags origin "$SOURCE_COMMIT"
fi

if [ -z "${IDF_PATH:-}" ]; then
  if [ -f "$HOME/esp-idf-v5.5.4/export.sh" ]; then
    IDF_PATH="$HOME/esp-idf-v5.5.4"
  elif [ -f "$HOME/esp/esp-idf-v5.5.4/export.sh" ]; then
    IDF_PATH="$HOME/esp/esp-idf-v5.5.4"
  elif [ -f "/c/Espressif/frameworks/esp-idf-v5.5.4/export.sh" ]; then
    IDF_PATH="/c/Espressif/frameworks/esp-idf-v5.5.4"
  fi
fi

if [ -z "${IDF_PATH:-}" ] || [ ! -f "$IDF_PATH/export.sh" ]; then
  echo "ESP-IDF v5.5.4 not found; set IDF_PATH to its directory." >&2
  exit 1
fi

actual_idf_commit=$(git -C "$IDF_PATH" rev-parse HEAD 2>/dev/null || true)
if [ "$actual_idf_commit" != "$IDF_COMMIT" ]; then
  echo "Wrong ESP-IDF commit; expected $IDF_COMMIT, got ${actual_idf_commit:-unknown}." >&2
  exit 1
fi

# ESP-IDF export activates the Python environment and the pinned toolchain.
# shellcheck source=/dev/null
source "$IDF_PATH/export.sh"
compiler=$(command -v riscv32-esp-elf-gcc || true)
case "$compiler" in
  *"/$TOOLCHAIN_VERSION/"*) ;;
  *) echo "Wrong riscv32-esp-elf toolchain; expected $TOOLCHAIN_VERSION, got ${compiler:-none}." >&2; exit 1 ;;
esac

mkdir -p "$output"
git -C "$repo" worktree add --detach "$source_dir" "$SOURCE_COMMIT"
git -C "$source_dir" submodule update --init --recursive

(
  cd "$source_dir"
  idf.py -B build_wave_43_verify \
    -D SDKCONFIG=build_wave_43_verify/sdkconfig \
    -D 'SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.defaults.wave_43' \
    build
)

printf '\nPASS: Wave43 firmware built from pinned commit %s\n' "$SOURCE_COMMIT"
for img in \
  "$source_dir/build_wave_43_verify/kernsigner.bin" \
  "$source_dir/build_wave_43_verify/bootloader/bootloader.bin" \
  "$source_dir/build_wave_43_verify/partition_table/partition-table.bin" \
  "$source_dir/build_wave_43_verify/ota_data_initial.bin"
do
  if command -v sha256sum >/dev/null 2>&1; then
    sha256sum "$img"
  else
    shasum -a 256 "$img"
  fi
done
printf 'This script does not flash any device.\n'
