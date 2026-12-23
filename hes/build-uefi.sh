#!/bin/bash
set -eu
cd "$(dirname "$0")/../upstream"
export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
export PATH="$PWD/../private/bin:/opt/homebrew/opt/llvm/bin:$PATH"
python3.14 ../hes/scripts/prepare-uefi.py
python3.14 unixnu build firmware -D ../hes --uefi ../private/silicium -j 8
