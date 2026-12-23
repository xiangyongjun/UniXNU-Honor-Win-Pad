#!/bin/bash
# Fetch only the source dependencies used by test-offline.sh --sources.
# Use a fresh checkout. Leave existing development trees untouched.
set -euo pipefail
cd "$(dirname "$0")/.."
sources=(upstream NativeMetal iceland sheng)
for dir in "${sources[@]}"; do
    if [[ -e $dir || -L $dir ]]; then
        echo "$dir already exists. Prepare test sources in a fresh checkout." >&2
        exit 1
    fi
done
mkdir -p .cache
stage=$(mktemp -d "$PWD/.cache/hes-sources.XXXXXX")
trap 'rm -rf "$stage"' EXIT
fetch_source() {
    local path="$stage/$1"
    git init -q "$path"
    git -C "$path" remote add origin "https://github.com/$2.git"
    git -C "$path" fetch -q --no-tags --depth=1 origin "$3"
    git -C "$path" checkout -q --detach FETCH_HEAD
    [[ $(git -C "$path" rev-parse HEAD) == "$3" ]]
}
apply_source_patch() {
    git -C "$stage/$1" apply --whitespace=error "$PWD/hes/patches/deps/$2.patch"
    git -C "$stage/$1" diff --check
}
fetch_source upstream UniXNU/UniXNU 484b8a6c688ff05271750ee98a81ebfb4a422453
git -C "$stage/upstream" submodule update --init --depth=1 -- \
    drivers/Adreno740 drivers/ArmCpu drivers/GopFramebuffer drivers/QcomGeniSpi kits/AdrenoPM4
fetch_source NativeMetal UniXNU/NativeMetal bb5a94e9436866d5ed7327c5229421c84f547f07
fetch_source iceland zhangxucheng018/UniXNU-iceland ed9dc17c91cfc994d755c8bc76c2de70aed3c20d
fetch_source sheng UniXNU/UniXNU-sheng 2b4662bca3615c412d73f565cc78d0d57639986e
apply_source_patch upstream unixnu
apply_source_patch upstream/drivers/ArmCpu armcpu
apply_source_patch NativeMetal native-metal-gen8
for dir in "${sources[@]}"; do
    [[ ! -e $dir && ! -L $dir ]]
    mv "$stage/$dir" "$dir"
done
echo 'Test sources prepared. Run bash hes/test-offline.sh --sources.'
