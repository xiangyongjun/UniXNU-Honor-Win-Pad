#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
export CCC_OVERRIDE_OPTIONS='#+-Wno-incompatible-sysroot x-Wno-unused-but-set-global'
# Legacy script name. HES-W00 requires 4 KiB translations.
case "${HES_PAGE_SIZE:-4096}" in
  4096|16384) export UNIXNU_PAGE_SIZE="${HES_PAGE_SIZE:-4096}" ;;
  *) echo "Unsupported page size" >&2; exit 2 ;;
esac
export HES_OFFLINE_OD=1
export HES_ACTIVE_BATCH=1 HES_SYSTEM_ROOT=1 HES_DATA_ROOT=1 HES_JOINT_USB=1
export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
if [[ "${HES_DPU:-0}" == 1 ]]; then
  python3.14 -B hes/scripts/check-hes-display.py >&2
  python3.14 -B hes/scripts/test-hes-dpu.py >&2
fi
mkdir -p private/hes16
if [[ ! -f private/hes16/data-od.dbr ]]; then
  python3.14 -B hes/scripts/prepare-od16.py
fi
if [[ "${HES_AUTO_LOGIN:-0}" == 1 && ! -f private/hes16/data-hes-login.dbr ]]; then
  python3.14 -B hes/scripts/prepare-hes-login.py
fi
if [[ "${HES_DOCK_VISIBLE:-0}" == 1 ]]; then
  [[ "${HES_DESKTOP_AWAKE:-0}" == 1 ]]
fi
if [[ "${HES_DESKTOP_AWAKE:-0}" == 1 ]]; then
  [[ "${HES_AUTO_LOGIN:-0}" == 1 ]]
  if [[ ! -f private/hes16/data-hes-awake.dbr ]]; then python3.14 -B hes/scripts/prepare-hes-awake.py; fi
  if [[ "${HES_DOCK_VISIBLE:-0}" == 1 && ! -f private/hes16/data-hes-quiet.dbr ]]; then
    python3.14 -B hes/scripts/prepare-hes-dock.py
  fi
  python3.14 -B hes/scripts/verify-hes-login.py
fi
log=$(mktemp)
trap 'rm -f "$log"' EXIT
bash hes/build-ufs-passive.sh | tee "$log"
w=$(head -1 "$log")
mkdir -p "$w/release"
python3.14 -B hes/scripts/preflight-e9.py "$w" | tee "$w/release/preflight.txt.tmp"
mv "$w/release/preflight.txt.tmp" "$w/release/preflight.txt"
