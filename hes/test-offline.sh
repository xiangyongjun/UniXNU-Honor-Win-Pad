#!/bin/bash
# Local simulations only. No access to USB or a target block device.
set -euo pipefail
cd "$(dirname "$0")/.."
export PYTHONDONTWRITEBYTECODE=1
python_bin=${PYTHON:-python3}
case "${1:-}" in
    ""|--sources) ;;
    *) echo "Usage: bash hes/test-offline.sh [--sources]" >&2; exit 2 ;;
esac
[[ $# -le 1 ]] || exit 2
"$python_bin" -B -c 'import sys
if not __debug__ or sys.version_info < (3, 11):
    sys.exit("Use Python 3.11+ with assertions enabled")'
if [[ ${1:-} == --sources ]]; then
    for path in upstream/drivers/{Adreno740,GopFramebuffer,QcomGeniSpi} upstream/kits/AdrenoPM4 \
                NativeMetal/cpp iceland/package/adreno840 sheng/package; do
        [[ -d $path ]] || { echo "Missing $path. See hes/README.md" >&2; exit 1; }
    done
fi
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
run() {
    for script in "$@"; do
        echo "Running $script"
        "$python_bin" -B "$script"
    done
}
run hes/scripts/test-{boot-events,boot-log-sink,frame-report,login-display-report,od-report,ufs-boot-summary,watch190}.py
run hes/scripts/test-{hes-dpu,gen8-pipes}.py hes/tests/touch_pair.py
xcrun clang++ -std=c++17 -fsanitize=address,undefined hes/tests/touch.cpp -o "$out/touch"
"$out/touch"
run hes/ufs/test-canoe-{client,s1-stack,esi,worker,waits,parallel,depth,dispatch}.py
run hes/system/test_{async_window,window_alloc}.py
bash hes/ufs/test.sh
if [[ ${1:-} == --sources ]]; then
    run hes/tests/{gpi,touch_publish}.py
    run hes/scripts/test-{surface-probe,gen8-clear,gen8-preamble,gen8-ring}.py
fi
echo "HES offline tests passed ${1:-without external sources}"
