#!/bin/bash
# Local-only regression run for the HES desktop build. No device access.
set -euo pipefail
cd "$(dirname "$0")/../.."
export PYTHONDONTWRITEBYTECODE=1
python_bin="${PYTHON:-python3}"
bash hes/ufs/test.sh
"$python_bin" hes/tests/gpi.py
if [[ -x private/shim-test/bin/python && -f private/hes-android/stock-117/tree/vendor/lib64/libafehalTHESCI1500.so ]]; then
    private/shim-test/bin/python -B hes/tests/goodix_stock.py
else
    echo "Stock Goodix parser replay skipped (Stock-117 HAL or local Unicorn environment unavailable)"
fi
for script in hes/ufs/{check_canoe_stock,check_canoe_icc,test-canoe-client,test-canoe-s1-stack,test-canoe-esi,test-canoe-worker,test-canoe-waits,test-canoe-parallel,test-canoe-depth,test-canoe-dispatch}.py \
              hes/system/test_async_window.py hes/system/test_window_alloc.py hes/scripts/{test-boot-events,test-ufs-boot-summary}.py; do
    "$python_bin" "$script"
done
export CHECK_ADAPTIVE=1 CHECK_TABLES=1 CHECK_AHEAD=1
unset CHECK_WIDE
"$python_bin" hes/system/test_window_io.py
CHECK_WIDE=1 "$python_bin" hes/system/test_window_io.py
if [[ $# == 1 ]]; then
    if grep -Fq 'UFS generic DMA enabled' "$1/release/preflight.txt"; then
        "$python_bin" hes/scripts/test-ufs-image.py "$1"
    fi
    if [[ -f "$1/d121-work/kernel.macho" ]]; then
        "$python_bin" hes/scripts/test-goodix-image.py "$1"
    else
        echo "Unpacked kernel unavailable. Skipping Goodix symbol check on archived release."
    fi
    grep -F 'Root publication, USB worker and compiled UFS read path verified' "$1/release/preflight.txt"
    (cd "$1/release" && shasum -a 256 -c SHA256SUMS)
fi
