#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
umask 077
w="$PWD/private/d12-work"
mkdir -p "$w"
if [ ! -f "$w/mac17j" ]; then
python3.14 - <<'PY'
import runpy
v=runpy.run_path('hes/gpu/kernelcache.py')
open('private/d12-work/mac17j','wb').write(v['buf'].raw[:v['n']])
PY
fi
echo "d1003b5143ffd88439b4d45b6017f587171cfe6855660bed05370a2ea5db9fe9  $w/mac17j" | shasum -a256 -c -
cd upstream/out/hes/macos-27.3-26C5035r/hes_macos/tree
extra=(--page-size "${HES_PAGE_SIZE:-4096}")
if [[ "${HES_ACTIVE_BATCH:-0}" == 1 ]]; then extra+=(--root com.apple.filesystems.apfs); fi
if [[ "${HES_SYSTEM_ROOT:-0}" == 1 ]]; then extra+=(--root com.apple.AppleFSCompression.AppleFSCompressionTypeZlib); fi
if [[ "${HES_DATA_ROOT:-0}" == 1 ]]; then
    roots=$(python3.14 -B "$w/../../hes/scripts/hes_prelink.py")
    while IFS= read -r bundle; do extra+=(--root "$bundle"); done <<< "$roots"
fi
python3.14 "$w/../../hes/scripts/hes-aes-link.py" ${extra[@]+"${extra[@]}"} --kernel build/xnu/ios-obj/*/mach*.unstripped.noctf --prelinked "$w/mac17j" --slide=0 --root com.apple.security.AppleImage4 --root com.apple.security.Image4 --root com.apple.kext.CoreTrust --root com.apple.driver.AppleMobileFileIntegrity --early-security-init com.apple.driver.AppleMobileFileIntegrity=0xfffffe0009840dd4 --root com.apple.iokit.IOStorageFamily --root com.apple.filesystems.hfs.kext --root com.apple.filesystems.tmpfs --root com.apple.iokit.IOSurface --root com.apple.iokit.IOMobileGraphicsFamily --output "$w/../d121-work/kernel.macho"
