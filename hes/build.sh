#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
K="$(xcrun --show-sdk-path)/System/Library/Frameworks/Kernel.framework/Headers"
out=private/build
mkdir -p "$out"
G=upstream/drivers/GopFramebuffer
python3 hes/panel.py
python3 hes/tests/snapshot.py
mkdir -p "$out/include/IOKit"
ln -sfn "$PWD/IOHIDFamily/IOHIDFamily" "$out/include/IOKit/hid"
ln -sfn "$PWD/IOHIDFamily/IOHIDSystem/IOKit/hidsystem" "$out/include/IOKit/hidsystem"
sed -e "s/30480/23040/g" -e "s/20320/36864/g" -e "s/3048/1440/g" -e "s/2032/2304/g" -e "s/Offline HID input probe/HONOR WIN Pad Input/g" -e "s/Offline touch digitizer/HONOR WIN Pad Touch/g" ShengHidInput/NativeHidInput.cpp > "$out/NativeHidInput.cpp"
for file in "$out"/NativeGOPPresenter.cpp "$out"/NativeHidInput.cpp hes/package/*.cpp; do
  [[ -f $file ]] || continue
  [[ $file != hes/package/HesTouchBoard.cpp ]] || continue  # XNU private headers, built by build_goodix.py
  clang++ -target arm64e-apple-macos26 -std=c++17 -ffreestanding -fno-exceptions -fno-rtti -fno-common -fno-use-cxa-atexit -fno-stack-protector -DNATIVE_HID_SOURCE_API=1 -DXNU_TARGET_OS_OSX=1 -DKERNEL -D__MACTYPES__ -nostdinc++ -isystem "$out/include" -isystem "$K" -I"$G" -Ihes/package -IShengHidInput -I"$out" -Iupstream/drivers/QcomGeniSpi -Isheng/package -Isheng/drivers/QcomDwc3 -O2 -c "$file" -o "$out/$(basename "$file" .cpp).o" || exit 1
done
clang -target arm64e-apple-macos26 -DKERNEL -ffreestanding -O2 -isystem "$K" -c upstream/drivers/QcomGeniSpi/GeniSpi.c -o "$out/GeniSpi.o"
for unit in QcomGlink QcomSmem; do
  clang -target arm64e-apple-macos26 -DKERNEL -ffreestanding -O2 -isystem "$K" -c "sheng/package/$unit.c" -o "$out/$unit.o"
done
xcrun libtool -static -o "$out/libHesDrivers.a" "$out"/{NativeGOPPresenter,NativeHidInput,HesInput,HesTouch,HesThp,HesGoodix,HesGoodixIRQ,GeniSpi,HesGop,HesKeys,HesPower,HesSoccp,HesPanel,QcomGlink,QcomSmem}.o
xcrun lipo -verify_arch arm64e "$out/libHesDrivers.a"
clang++ -std=c++17 -fsanitize=address,undefined hes/tests/test.cpp -o "$out/test"
"$out/test"
python3 hes/tests/live.py
clang++ -std=c++17 -I"$out" -Isheng/drivers/QcomDwc3 -fsanitize=address,undefined hes/tests/panel-power.cpp hes/package/HesPanel.cpp -o "$out/panel-power"
"$out/panel-power"
clang++ -std=c++17 -fsanitize=address,undefined hes/tests/touch.cpp -o "$out/touch-test"
"$out/touch-test"
python3 -B hes/tests/touch_publish.py
python3 -B hes/tests/touch_pair.py
clang++ -std=c++17 -fsanitize=address,undefined -Iupstream/drivers/QcomGeniSpi hes/tests/thp.cpp hes/package/HesThp.cpp -o "$out/thp-test"
"$out/thp-test"
clang++ -std=c++17 -fsanitize=address,undefined -Iupstream/drivers/QcomGeniSpi hes/tests/goodix.cpp hes/package/HesGoodix.cpp hes/package/HesThp.cpp -o "$out/goodix-test"
"$out/goodix-test"
if [[ ${1:-} == --gpu ]]; then
    bash hes/gpu-check.sh
    for sym in _native_gop_handoff_call _native_gop_handoff_memory; do
        nm -gU "$out/libHesDrivers.a" | grep -q " $sym$"
    done
fi
