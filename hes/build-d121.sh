#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
export PATH="$PWD/private/bin:/opt/homebrew/opt/llvm/bin:$PATH"
export HES_REV=121 HES_D114=1
w=private/d121-work
mkdir -p "$w"
for t in card ufs107 smmu108 bank114 sample114 hold117 check118 pre119 pre120 pre121; do
 xcrun clang++ -std=c++17 -fsanitize=address,undefined hes/display/test-$t.cpp -o "$w/test-$t"
 "$w/test-$t"
done
xcrun clang++ -std=c++17 -fsanitize=address,undefined hes/system/test-route109.cpp -o "$w/test-route109"
"$w/test-route109"
(cd private/hes-d120 && shasum -a256 -c SHA256SUMS)
cp -pR private/d104-work/{root.dmg,trust.bin,stage,job.plist} "$w/"
if [[ "${HES_RAM_STATUS:-0}" == 1 ]]; then bash hes/scripts/ram-status-build.sh "$w"; fi
if [[ "${HES_KERNEL_READY:-0}" != 1 ]]; then bash hes/build-kernel.sh; fi
if [[ "${HES_SYSTEM_ROOT:-0}" == 1 ]]; then
  echo '002db2e6ee9000c891bad43247bfa9c55ad6d3b2ee62e6c0b9e1965e78926da6  private/d105-work/system-trust.bin' | shasum -a256 -c -
  cp private/d105-work/system-trust.bin "$w/trust.bin"
fi
bash hes/prelink-d121.sh
python3.14 hes/display/verify.py "$w"
private/shim-test/bin/python hes/scripts/test-reset-d49.py "$w/kernel.macho"
python3.14 hes/scripts/verify-hes-aes.py "$w/kernel.macho"
grep -aq 'HES D121 P' "$w/kernel.macho"
bash hes/volume-d88.sh
HES_REV=113 HES_D115=1 HES_D116=1 HES_D117=1 HES_D118=1 HES_D110=1 HES_D111=1 HES_D112=1 HES_UFS_D47=1 bash hes/build-uefi.sh
python3.14 hes/scripts/test-route-d113.py
python3.14 hes/scripts/test-map116.py
python3.14 hes/scripts/test-handoff118.py
HES_PACK_REV=121 bash hes/pack-d46.sh
private/shim-test/bin/python hes/scripts/test-shim-d88.py
private/shim-test/bin/python hes/scripts/test-d88.py
python3.14 hes/scripts/test-pmic-d99.py
(cd private/hes-d121 && shasum -a 256 -c SHA256SUMS)
