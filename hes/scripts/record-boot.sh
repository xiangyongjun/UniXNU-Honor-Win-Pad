#!/bin/bash
# Read-only capture. Start with the tablet in fastboot. Never flashes or reboots.
set -euo pipefail
umask 077
cd "$(dirname "$0")/../.."
serial=${1:?serial required}
# Include the pre-reboot wait and late failures on a 30-minute run.
seconds=${2:-2400}
[[ $seconds =~ ^[1-9][0-9]*$ ]] || { echo "invalid duration" >&2; exit 2; }
dest=$(mktemp -d "$PWD/private/boot-log.XXXXXX")
echo "$dest"
summarize_capture() {
    python3 -B hes/scripts/boot-events.py < "$dest/raw.jsonl" > "$dest/events.txt" || return 1
    python3 -B hes/scripts/frame-report.py < "$dest/events.txt" > "$dest/frames.txt" || echo "Frame report unavailable" >&2
    python3 -B hes/scripts/login-display-report.py < "$dest/events.txt" > "$dest/timeline.txt" || echo "Boot timeline unavailable" >&2
    python3 -B hes/scripts/od-report.py < "$dest/events.txt" > "$dest/od-report.txt"
}
trap summarize_capture EXIT
set --
if [[ "${HES_ADAPTIVE_USB:-0}" == 1 ]]; then set -- --adaptive-usb; fi
caffeinate -i python3 -uB hes/scripts/watch190.py --serial "$serial" --d9 --seconds "$seconds" "$@" 2>"$dest/error.log" | python3 -uB hes/scripts/boot-log-sink.py "$dest" 2>"$dest/summary-error.log"
