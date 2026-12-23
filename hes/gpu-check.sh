#!/bin/bash
# Offline arm64e build. Optional argument: prepared UniXNU tree with an XNU compile record.
set -euo pipefail
cd "$(dirname "$0")/.."
shasum -a256 -c hes/gpu-firmware.sha256
dt=private/live.dtb
node=/soc/qcom,kgsl-3d0@3d00000
test "$(fdtget -tx "$dt" "$node" qcom,chipid)" = 44050a01
test "$(fdtget -ts "$dt" "$node" compatible)" = "qcom,adreno-gpu-gen8-2-1 qcom,kgsl-3d0"
test "$(fdtget -tx "$dt" /soc/kgsl-smmu@3da0000 reg)" = '0 3da0000 0 40000'
test "$(fdtget -tx "$dt" /soc/qcom,gmu@3d37000 reg)" = '0 3d37000 0 68000 0 3d40000 0 10000'
out=private/gpu
K="$(xcrun --show-sdk-path)/System/Library/Frameworks/Kernel.framework/Headers"
python3 hes/gpu/kernelcache.py
python3 hes/gpu/prepare.py
a="$out/src"
d=upstream/drivers/Adreno740
k=upstream/kits
flags=(-target arm64e-apple-macos26 -O2 -ffreestanding -fno-stack-protector -DXNU_TARGET_OS_OSX=1 -DKERNEL -D__MACTYPES__ -isystem "$K" -I"$a" -I"$d" -I"$k/ArmSmmu4K" -I"$k/AdrenoFirmware" -I"$k/AdrenoPM4" -Iupstream/drivers/AdrenoMetal)
clang -fsanitize=address,undefined -I"$a" hes/gpu/firmware-test.c "$a"/Iceland{Gmu,Hfi,CmdDb}.c -o "$out/fwtest"
"$out/fwtest"
if [[ "${HES_HWSCHED_PROBE:-0}" == 1 ]]; then
    python3 -B hes/gpu/secure_csw.py --test
    python3 -B - <<'PY'
import subprocess, tempfile
with tempfile.TemporaryDirectory() as tmp:
    d = 'upstream/kits/AdrenoFirmware'
    flags = ['-Wall','-Wextra','-Werror','-fsanitize=address,undefined']
    subprocess.run(['clang',*flags,'-c',d+'/AdrenoHfi.c','-o',tmp+'/hfi.o'],check=True)
    subprocess.run(['clang++','-std=c++17',*flags,'-I'+d,'hes/gpu/hwsched-test.cpp',tmp+'/hfi.o','-o',tmp+'/test'],check=True)
    subprocess.run([tmp+'/test'],check=True)
PY
fi
if [[ $# == 1 ]]; then
    test -f "$1/build/xnu/ios-obj/DEVELOPMENT_ARM64_BCM2837/iokit/DEVELOPMENT/IOPlatformExpert.cpo.json" || { echo "Missing XNU compile record" >&2; exit 1; }
    exec python3 hes/gpu/archive.py "$1"
fi
test $# = 0
ok=0
bad=0
for src in "$k"/ArmSmmu4K/ArmSmmu4K{,Audit,Context,Live,Mmio,Program,Streams,TableMemory}.c "$k"/AdrenoFirmware/Adreno{Firmware,Hfi}.c "$k"/AdrenoPM4/AdrenoPM4.c "$a"/*.c "$a"/*.cpp "$d"/NativeAdreno{Cpu,GmuMemory,Memory,Pool,SmmuContext,SmmuMemory,Vm,Submit,Preempt,UserClient,Publish,Accelerator}.cpp; do
    name=$(basename "$src")
    extra=(-std=gnu11)
    if [[ $src == *.cpp ]]; then
        extra=(-std=c++17 -nostdinc++ -fno-rtti -fno-exceptions -fno-use-cxa-atexit)
    fi
    case "$name" in
        NativeAdrenoCpu.cpp) extra+=(-DKERNEL_PRIVATE -Ixnu/pexpert -I"$out/include" -include "$out/include/cpu.h" -include IOKit/IOLib.h);;
        NativeAdrenoUserClient.cpp) extra+=(-include "$out/include/role.h");;
        NativeAdrenoPublish.cpp) extra+=(-DPRIVATE -DKERNEL_PRIVATE -I"$out/include" -include "$out/include/publish.h" -include "$a/NativeAdrenoGpuContext.h");;
    esac
    if clang "${flags[@]}" "${extra[@]}" -c "$src" -o "$out/$name.o" 2>"$out/$name.log"; then
        ok=$((ok+1))
    else
        bad=$((bad+1))
        echo "$name $(grep -m1 'error:' "$out/$name.log")"
    fi
done
echo "$ok compiled, $bad failed"
test "$bad" = 0

python3 hes/gpu/archive.py
