#!/bin/bash
set -eu
cd "$(dirname "$0")/../upstream"
export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
export PATH="$PWD/../private/bin:/opt/homebrew/opt/llvm/bin:$PATH"
if [[ "${HES_EDGE:-0}" == 1 ]]; then
  [[ "${HES_DESKTOP:-0}" == 1 ]]
  export CCC_OVERRIDE_OPTIONS="${CCC_OVERRIDE_OPTIONS:-#} +-D__ARM_AMP__=1"
fi
python3.14 unixnu defconfig hes_macos_defconfig -D ../hes
python3.14 ../hes/system/root_config.py
if [[ "${HES_SYSTEM_ROOT:-0}" == 1 ]]; then
  export MAKEFLAGS="${MAKEFLAGS:-} vfs_syscalls.o_CFLAGS_ADD=-DXNU_OWNER_ROOT_AUDIT=1"
fi
# Keep __FILE__ source-relative so the full macOS fileset fits __PRELINK_TEXT.
if [[ "${HES_DATA_ROOT:-0}" == 1 ]]; then
  export CCC_OVERRIDE_OPTIONS="${CCC_OVERRIDE_OPTIONS:-#} +-fmacro-prefix-map=$PWD/out/hes/macos-27.3-26C5035r/hes_macos/tree/.cache/xnu-work/="
fi
if [[ "${HES_QUIET_BOOT:-0}" == 1 ]]; then
  export MAKEFLAGS="${MAKEFLAGS:-} arm_init.o_CFLAGS_ADD=-DHES_QUIET_BOOT=1 start.o_SFLAGS_ADD=-DHES_QUIET_BOOT=1 start.o_INCFLAGS=-DHES_QUIET_BOOT=1"
else
  export MAKEFLAGS="${MAKEFLAGS:-} start.o_INCFLAGS=-DHES_EARLY_PIXEL_TRACE=1"
fi
python3.14 unixnu kernel --skip-prelink -j 8
