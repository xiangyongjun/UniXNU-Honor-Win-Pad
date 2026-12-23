#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
export HES_PASSIVE_LINK=1 HES_PASSIVE_PACKAGE=1 HES_KERNEL_READY=0
if [[ "${HES_JOINT_USB:-0}" == 1 ]]; then
  [[ "${HES_ACTIVE_BATCH:-0}" == 1 && "${HES_SYSTEM_ROOT:-0}" == 1 ]]
  export HES_D135=1 HES_D136=1 HES_D139=1 HES_D153=1
fi
kind=ufs-diag
if [[ "${HES_ACTIVE_BATCH:-0}" == 1 ]]; then
  kind=ufs-active
  export HES_D126=1 HES_PASSIVE_RELEASE=1 HES_RAM_RETURN=1 HES_RAM_STATUS=1 HES_EXIT_RECORD=1
fi
dest=$(mktemp -d "$PWD/private/$kind.XXXXXX")
echo "$dest"
(cd private/hes-d121 && shasum -a 256 -c SHA256SUMS)
mkdir private/.ufs-diag-lock
restore(){
  for dir in d121-work hes-d121; do
    if [[ -d "$dest/old-$dir" ]]; then
      if [[ -e private/$dir ]]; then mv "private/$dir" "$dest/$dir"; fi
      mv "$dest/old-$dir" "private/$dir"
    fi
  done
  rmdir private/.ufs-diag-lock
}
trap restore EXIT
for dir in d121-work hes-d121; do mv "private/$dir" "$dest/old-$dir"; done
xcrun clang++ -std=c++17 -DHES_PASSIVE_LINK -fsanitize=address,undefined hes/display/test-pre121.cpp -o "$dest/test"
"$dest/test"
bash hes/build-d121.sh >"$dest/build.log" 2>&1 || { tail -10 "$dest/build.log"; exit 1; }
grep -aq 'passive UFS E%u' private/d121-work/kernel.macho
(cd private/hes-d121 && shasum -a 256 -c SHA256SUMS)
echo verified >"$dest/status"
