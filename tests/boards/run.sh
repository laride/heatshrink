#!/usr/bin/env bash
# Run after sourcing the chosen ESP-IDF export.sh. Use a fresh build directory
# for each configuration so cached sdkconfig settings cannot affect comparisons.
set -euo pipefail
if [[ $# != 4 ]]; then
    echo "usage: $0 TARGET PORT BUILD_DIRECTORY SIMD(y|n)" >&2
    exit 2
fi
: "${IDF_PATH:?Source ESP-IDF export.sh first}"
target=$1
port=$2
build_dir=$3
simd=$4
case "$target" in
    esp32c5|esp32s3) frequency=240 ;;
    esp32p4) frequency=400 ;;
    esp32s31) frequency=320 ;;
    *) echo "unsupported benchmark target: $target" >&2; exit 2 ;;
esac
[[ $simd == y || $simd == n ]] || exit 2
[[ $target != esp32c5 || $simd == n ]] || exit 2
if [[ -e $build_dir ]]; then
    echo "Use a fresh build directory: $build_dir" >&2
    exit 2
fi
mkdir -p "$build_dir"
build_dir=$(cd "$build_dir" && pwd)
root_dir=$(cd "$(dirname "$0")/../.." && pwd)
cat > "$build_dir/defaults" <<EOF
CONFIG_ESP_TASK_WDT_EN=n
CONFIG_COMPILER_OPTIMIZATION_PERF=y
CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ_$frequency=y
CONFIG_HEATSHRINK_DYNAMIC_ALLOC=y
CONFIG_HEATSHRINK_FAST_BACKREF_COPY=y
CONFIG_HEATSHRINK_FAST_BIT_WRITER=y
CONFIG_HEATSHRINK_SIMD_BACKREF_COPY=$simd
EOF
if [[ $target == esp32p4 ]]; then
    echo 'CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y' >> "$build_dir/defaults"
fi
idf.py -C "$root_dir/test_apps/heatshrink_test" -B "$build_dir/build" \
    -D IDF_TARGET="$target" -D SDKCONFIG="$build_dir/sdkconfig" \
    -D SDKCONFIG_DEFAULTS="$build_dir/defaults" -p "$port" build flash \
    2>&1 | tee "$build_dir/build.log"
python "$root_dir/tests/boards/run_serial.py" "$port" | tee "$build_dir/test.log"
