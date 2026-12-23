#!/bin/bash
set -euo pipefail
w=$1
python3 - "$w" <<'PY'
from pathlib import Path
import sys
w=Path(sys.argv[1])
s=Path('hes/scripts/d104-input.sh').read_text()
assert 'target=40' in s and 'target=90' in s
s=s.replace('target=40','target=8').replace('target=90','target=20')
mark="printf 'D64 D104 EARLY"
assert s.count(mark)==1
(w/'ram-input.sh').write_text(s.replace(mark,Path('hes/scripts/ram-status.sh').read_text()+mark))
PY
/bin/bash -n "$w/ram-input.sh"
tmp=$(mktemp -d /private/tmp/hes-ram.XXXXXX)
trap 'rmdir "$tmp"' EXIT
hdiutil attach -nobrowse -owners off -mountpoint "$tmp" "$w/root.dmg"
trap 'hdiutil detach "$tmp" && rmdir "$tmp"' EXIT
cmp hes/scripts/d104-input.sh "$tmp/private/etc/d104-input.sh"
install -m444 "$w/ram-input.sh" "$tmp/private/etc/d104-input.sh"
cmp "$w/ram-input.sh" "$tmp/private/etc/d104-input.sh"
hdiutil detach "$tmp"
trap - EXIT
rmdir "$tmp"
python3.14 hes/scripts/owners-d43.py "$w/root.dmg"
