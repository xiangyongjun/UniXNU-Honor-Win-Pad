#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
for src in hes/ufs/test*.cpp; do
  xcrun clang++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined "$src" -o "$out/test"
  "$out/test"
  echo "$src OK"
done
xcrun clang++ -target arm64e-apple-macos15 -std=c++17 -ffreestanding -fno-exceptions -fno-rtti -fno-stack-protector -Os -Wall -Wextra -Werror -c hes/ufs/arm64e.cpp -o "$out/host.o"
xcrun nm -u "$out/host.o" > "$out/undefined"
if grep -vE '(^_IOMallocAligned$|^_IOFreeAligned$|^_ml_vtophys$|^_armcpu_spi_claim$|^_armcpu_spi_attach$|^_armcpu_spi_mask$|_memset$|_bzero$|_memcpy$)' "$out/undefined"; then exit 1; fi
echo "arm64e compile and symbol check OK"
ref="${YLP_UFS_CORE:-private/ylp181cf/drivers/ufs/core}"
if [[ -f "$ref/ylp181h-dma.h" ]]; then
  xcrun clang++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined -I"$ref" hes/ufs/compare-181cf.cpp -o "$out/compare"
  "$out/compare"
else
  echo "181cf differential test skipped: set YLP_UFS_CORE to the patched drivers/ufs/core directory"
fi
if [[ -f private/live.dtb ]]; then
  node=/soc/apps-smmu@15000000
  [[ "$(fdtget -tu private/live.dtb "$node" '#global-interrupts')" == 1 ]]
  xcrun clang++ -std=c++17 -Wall -Wextra -Werror hes/ufs/check-irq.cpp -o "$out/check-irq"
  fdtget -tu private/live.dtb "$node" interrupts | "$out/check-irq"
fi
if [[ -f private/live.dtb ]]; then
  smmu=$(fdtget -tu private/live.dtb /soc/apps-smmu@15000000 phandle)
  usb=$(fdtget -ts private/live.dtb /__symbols__ dwc3_0)
  [[ "$(fdtget -tu private/live.dtb "$usb" iommus)" == "$smmu 64 0" ]]
  [[ "$(fdtget -tu private/live.dtb /soc/ufshc@1d84000 iommus)" == "$smmu 96 0" ]]
  echo "live.dtb: DWC3 and UFS share apps SMMU with exact SIDs 0x40 and 0x60"
fi
if [[ -f private/live.dtb ]]; then
  usb_region=$(fdtget -ts private/live.dtb /__symbols__ dwc3_mem_region)
  usb_id=$(fdtget -tx private/live.dtb "$usb" phandle)
  [[ "$(fdtget -tx private/live.dtb "$usb" memory-region)" == "$(fdtget -tx private/live.dtb "$usb_region" phandle)" ]]
  [[ "$(fdtget -tx private/live.dtb "$usb_region" iommu-addresses)" == "$usb_id 0 0 0 90000000 $usb_id 0 f0000000 ffffffff 10000000" ]]
  ufs=/soc/ufshc@1d84000
  [[ "$(fdtget -tu private/live.dtb "$ufs" interrupts)" == "0 265 4" ]]
  echo "live.dtb: UFS SPI 265, INTID 297, level high"
  ufs_region=$(fdtget -ts private/live.dtb /__symbols__ ufshc_dma_resv)
  [[ "$(fdtget -tx private/live.dtb "$ufs" memory-region)" == "$(fdtget -tx private/live.dtb "$ufs_region" phandle)" ]]
  [[ "$(fdtget -tx private/live.dtb "$ufs_region" iommu-addresses)" == "$(fdtget -tx private/live.dtb "$ufs" phandle) 0 0 0 1000" ]]
  for client in "$ufs" "$usb" /soc/apps-smmu@15000000; do
    fdtget -p private/live.dtb "$client" | grep -Fxq dma-coherent
    [[ -z "$(fdtget -tx private/live.dtb "$client" dma-coherent)" ]]
    if fdtget -p private/live.dtb "$client" | grep -Fxq dma-noncoherent; then
      echo "Conflicting coherency declaration on $client" >&2
      exit 1
    fi
  done
  echo "live.dtb: UFS, DWC3 and apps SMMU declare coherent DMA"
  echo "live.dtb: D137 USB and UFS IOVA exclusions verified"
fi
if [[ -f private/live.dtb ]]; then
  python3 hes/ufs/audit152.py private/live.dtb
fi
