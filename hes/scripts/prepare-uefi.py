import os
from pathlib import Path
import re, csv
r=Path(__file__).resolve().parents[2]
u=r/'private/silicium'
src=r/'private/mu/Platforms/Xiaomi/myronPkg'
dst=u/'Platforms/Honor/hesPkg'
mods=['UniXNUPkg/Application/UniXNU/UniXNU.inf','UniXNUPkg/Driver/UniXNUDxe/UniXNUDxe.inf','hesPkg/DarwinBoot/DarwinBoot.inf','hesPkg/UniXNURamDiskDxe.inf','MdeModulePkg/Universal/Disk/DiskIoDxe/DiskIoDxe.inf']
ram=[(int(a,16),int(b,16)+1) for a,b in re.findall(r'^([a-f0-9]+)-([a-f0-9]+) : System RAM$',(r/'private/iomem.txt').read_text(),re.M)]
res=[(int(row['base'],16),int(row['end_exclusive'],16)) for row in csv.DictReader((r/'hes/live-reservations.csv').open()) if row['base']]
for f in src.rglob('*'):
 if not f.is_file(): continue
 out=dst/str(f.relative_to(src)).replace('myron','hes')
 out.parent.mkdir(parents=True,exist_ok=True)
 s=f.read_text().replace('myron','hes')
 if f.suffix=='.dsc':
  s=re.sub(r'!elseif .*?\!endif','!endif',s,flags=re.S)
  for a,b in [('Kailua','Kaanapali'),('Xiaomi','HONOR'),('Redmi K90 Pro Max','WIN Pad'),('25102RKBEC','HES-W00'),('d24ap','HES_W00_VA'),('|1200','|1440'),('|2608','|2304'),('0xA760D000','0xAA60D000'),('DRIVER      = 1','DRIVER      = 0')]: s=s.replace(a,b)
  s=s.split('[Components]')[0]+'  UniXNULib|UniXNUPkg/Library/UniXNULib/UniXNULib.inf\n  FdtLib|MdePkg/Library/BaseFdtLib/BaseFdtLib.inf\n[Components]\n'+'\n'.join('  '+m for m in mods)+'\n'
 if f.suffix=='.fdf':
  s='\n'.join(l for l in s.splitlines() if not any(x in l for x in ['Acpi','ACPI','IortDt','RamManager','Extra.fdf']))+'\n'
  s=s.replace('!include Include/RAW.inc','\n  '.join('INF '+m for m in mods))
 if f.suffix=='.inc':
  s='\n'.join(l for l in s.splitlines() if 'aston' not in l and 'Binaries/' not in l)+'\n'
  if f.name=='RAW.inc':s=''
 if f.name=='MemoryMapLib.c':
  layout=s[s.index('  {"FD_Reserved"'):s.index('  {"Kernel"')].replace('0xA7','0xAA')
  layout+='''  {"HES_Payload", 0xAB000000, 0x02600000, AddMem, SYS_MEM, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},
  {"DXE_Heap", 0xB8000000, 0x0BDD0000, AddMem, SYS_MEM, SYS_MEM_CAP, Conv, WRITE_BACK_XN},
  {"XNU_RAM", 0x8C0000000, 0x325800000, AddMem, SYS_MEM, SYS_MEM_CAP, Conv, WRITE_BACK_XN},
'''
  last=0
  for a,n in re.findall(r'0x([0-9A-F]+), 0x([0-9A-F]+)',layout):
   a=int(a,16); b=a+int(n,16)
   assert last<=a and any(x<=a<b<=y for x,y in ram) and not any(x<b and y>a for x,y in res),hex(a)
   last=b
  s=s[:s.index('  // Stock reserved')]+layout+'''  {"Display_Reserved", 0xFC800000, 0x02B00000, AddMem, MEM_RES, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},
'''+s[s.index('  // Other Memory'):]
 out.write_text(s)
(u/'Resources/Configs/hes.toml').write_text('[boot_shim]\nrequires_kernel_header=true\n[uefi_fd]\nbase=0xAA100000\nsize=0x300000\n[boot_image_kernel]\nkernel_compression="none"\nappend_dtb=false\n[boot_image]\nheader_version=4\n')
# This SEC does not preserve x0 in a HOB. Publish only the FAT copied by hes-shim.
driver=r/'upstream/package/UniXNUPkg/Driver/UniXNURamDiskDxe'
for f in driver.glob('*.inf'):
 (dst/f.name).write_bytes(f.read_bytes())
f=driver/'UniXNURamDiskDxe.c'
s=f.read_text()
s=s[:s.index('// Mu-Silicium SEC')]+s[s.index('#define RAM_BLOCK_SIZE'):]
s=s[:s.index('PublishInitrd (')]+'''PublishInitrd (VOID)
{
  EFI_STATUS Status;
  EFI_HANDLE Handle;
  UINT64 Start = 0xAB000000;
  UINT64 End = 0xAD600000;
  if (CompareMem ((CONST VOID *)(UINTN)Start, "HESLZMA1", 8) != 0) {
    return;
  }
'''+s[s.index('  mRamBase = (UINT8'): ]
s=s[:s.index('  EFI_HOB_GUID_TYPE  *Hob;')]+'''  PublishInitrd ();
  return EFI_SUCCESS;
}
'''
(dst/f.name).write_text(s)
# HES diagnostic console: start an assertion on a fresh line away from rounded corners.
import shutil
lib='FrameBufferSerialPortLib'
shutil.copytree(u/'Silicon/Silicium/SiliciumPkg/Library'/lib,dst/lib,dirs_exist_ok=True)
c=dst/lib/(lib+'.c')
s=c.read_text()
marker='  // Write Debug Message to Frame Buffer'
assert marker in s
s=s.replace(marker,'''  if (FbLength >= (UINT64)FB_WIDTH * FB_HEIGHT * FB_BPP + sizeof (EFI_FRAME_BUFFER_POSITION)) {
    EFI_FRAME_BUFFER_POSITION *Pos;
    EFI_FRAME_BUFFER_POSITION Max;
    GetFbPositions (FbBase, FbLength, GetFontScale (), &Pos, &Max);
    if (Pos->XPos >= Max.XPos || Pos->YPos >= Max.YPos) {
      Pos->XPos = 0;
      Pos->YPos = 2;
    }
    if (NumberOfBytes >= 6 && CompareMem (Buffer, "ASSERT", 6) == 0) {
      Pos->XPos = 0;
      Pos->YPos = 4;
      ZeroMem ((UINT8 *)(UINTN)FbBase + 108 * FB_WIDTH * FB_BPP, 540 * FB_WIDTH * FB_BPP);
      CONST CHAR8 *Tag = "HES-W00 D45";
      while (*Tag != 0) {
        WriteFrameBuffer (FbBase, FbLength, (UINT8)*Tag++);
      }
      Pos->XPos = 0;
      Pos->YPos = 6;
    }
  } else {
    if (InterruptState) { ArmEnableInterrupts (); }
    return 0;
  }
'''+marker)
for revision in range(108, 47, -1):
    if os.environ.get(f'HES_D{revision}') == '1':
        s = s.replace('HES-W00 D45', f'HES-W00 D{revision}')
        break
if os.getenv('HES_QUIET_BOOT')=='1':
    assert os.getenv('HES_DESKTOP')=='1'
    pos=s.index('{',s.index('SerialPortWrite ('))+1
    s=s[:pos]+'\n  return NumberOfBytes; // HES quiet framebuffer console\n'+s[pos:]
c.write_text(s)
dsc=dst/'hes.dsc'
dsc.write_text(dsc.read_text().replace('[LibraryClasses]', '[LibraryClasses]\n  SerialPortLib|hesPkg/FrameBufferSerialPortLib/FrameBufferSerialPortLib.inf'))
# No interactive FormBrowser2 in this diagnostic FD. Use BmDriverHealth's
# documented ZeroGuid configuration, leaving all debug assertions enabled.
section='[PcdsFixedAtBuild]'
content=dsc.read_text()
assert content.count(section)==1
key='gEfiMdeModulePkgTokenSpaceGuid.PcdDriverHealthConfigureForm'
dsc.write_text(content.replace(section, section+'\n  '+key+'|{'+', '.join(['0x00']*16)+'}'))

# Decode the compact HES FAT with the same Mu LZMA implementation as the FD.
lz=next((r/'upstream/out/feeds').glob('mu_basecore-*/MdeModulePkg/Library/LzmaCustomDecompressLib'))
shutil.copytree(lz,dst/'HesLzma',dirs_exist_ok=True)
inf=dst/'UniXNURamDiskDxe.inf'
s=inf.read_text().replace('[Sources]', '[Sources]\n  HesLzma/LzmaDecompress.c\n  HesLzma/Sdk/C/LzmaDec.c')
s=s.replace('[Packages]', '[Packages]\n  MdeModulePkg/MdeModulePkg.dec')
inf.write_text('\n'.join(line for line in s.splitlines() if 'gEfiDecompressProtocolGuid' not in line)+'\n')
c=dst/'UniXNURamDiskDxe.c'
s=c.read_text().replace('UNXNFAT1','HESLZMA1').replace('(1024 * 1024)','(4 * 1024 * 1024)')
s=s.replace('#include <Protocol/Decompress.h>','#include "HesLzma/LzmaDecompressLibInternal.h"')
s=s.replace('STATIC EFI_DECOMPRESS_PROTOCOL  *mDecompress;', 'STATIC BOOLEAN mPacked;')
s=s.replace('mDecompress != NULL','mPacked').replace('Length < 8','Length <= 13')
s=s.replace('mDecompress->GetInfo (mDecompress, ', 'LzmaUefiDecompressGetInfo (')
s=s.replace('mDecompress->Decompress (mDecompress, ', 'LzmaUefiDecompress (').replace('mChunkCache, DestinationBytes, mScratch, ScratchBytes','mChunkCache, mScratch')
s=s.replace('DestinationBytes != Expected','DestinationBytes != Expected || ReadUnaligned64 ((CONST UINT64 *)(mRamBase + Offset + 5)) != Expected')
s=s[:s.index('    Status = gBS->LocateProtocol (&gEfiDecompress')]+'''    mPacked = TRUE;
'''+s[s.index('    mChunkCache = AllocatePool'):]
assert 'mDecompress' not in s and '4 * 1024 * 1024' in s
c.write_text(s)

# HES recovery uses one pinned original v1 module. Keep the v2 parser intact.
import hashlib
import shutil
driver = dst/'DarwinBoot'
shutil.copytree(r/'upstream/drivers/DarwinBoot/DarwinBootPkg/Driver', driver, dirs_exist_ok=True)
bundle = (r/'private/d45-work/trust.bin').read_bytes()
if hashlib.sha256(bundle).hexdigest() != 'af64c7edf08583b68dd562f5cd64a1139d1b116ce2c6258a6d7f07da43968b6a':
    raise SystemExit('Unexpected recovery bundle')
source = driver/'DarwinBoot.c'
text = source.read_text()
guard = '  if (Size < 8) { return FALSE; }'
start = text.index(guard, text.index('ValidTrustCaches ('))
array = ',\n'.join(','.join(str(b) for b in bundle[i:i+24]) for i in range(0,len(bundle),24))
check = """  STATIC CONST UINT8 HesRestoreBundle[] = {
%s
  };
  if (Size == sizeof (HesRestoreBundle) &&
      CompareMem (Data, HesRestoreBundle, Size) == 0) {
    return TRUE;
  }
""" % array
source.write_text(text[:start] + check + text[start:])

# D45: report visible Block I/O handles before the kernel hand-off.
inf = driver/'DarwinBoot.inf'
inf.write_text(inf.read_text().replace('[LibraryClasses]', '[LibraryClasses]\n  DevicePathLib'))
text = source.read_text()
marker = '  DEBUG ((DEBUG_ERROR, "kernel   va'
assert text.count(marker) == 1
probe = (r/'hes/scripts/hes-storage-probe.inc').read_text()
source.write_text('#include <Uefi.h>\n#include <Library/DevicePathLib.h>\n' + text.replace(marker, probe + marker))

# Opt-in diagnostic only. Keep D45 RAM payload and storage inventory unchanged.
if os.environ.get('HES_UFS_D46') == '1' or os.environ.get('HES_UFS_D47') == '1':
    mm = dst/'Library/MemoryMapLib/MemoryMapLib.c'
    anchor = '  {"CRYPTO0_CRYPTO"'
    data = mm.read_text()
    assert data.count(anchor) == 1
    mm.write_text(data.replace(anchor, '  {"HES_UFSHC", 0x01D84000, 0x00001000, AddDev, MMAP_IO, UNCACHEABLE, MmIO, NS_DEVICE},\n'+anchor))
    inf.write_text(inf.read_text().replace('[LibraryClasses]', '[LibraryClasses]\n  IoLib'))
    sample = (r/'hes/scripts/hes-ufs-d46.inc').read_text()
    if os.environ.get('HES_UFS_D47') == '1':
        from ufs_d47 import combined_probe
        sample = combined_probe()
    source.write_text('#include <Library/IoLib.h>\n'+source.read_text().replace(marker, sample+marker))

if os.environ.get('HES_D86') == '1':
    delay = r"""
  DEBUG ((DEBUG_ERROR, "D86 UEFI WAIT 12 S\n"));
  for (UINTN Second = 0; Second < 12; ++Second) {
    gBS->Stall (1000000);
  }
  DEBUG ((DEBUG_ERROR, "D86 UEFI WAIT DONE\n"));
"""
    original = source.read_text()
    assert original.count(marker) == 1
    source.write_text(original.replace(marker, delay + marker))

if any(os.environ.get(f'HES_D{n}') == '1' for n in (87, 88, 89, 90, 91, 92, 96, 97, 98)):
    sample = r"""
  {
    register UINT64 R0 __asm__("x0") = 0x86000006U;
    register UINT64 R1 __asm__("x1") = 0;
    register UINT64 R2 __asm__("x2") = 0;
    register UINT64 R3 __asm__("x3") = 0;
    __asm__ volatile ("smc #0" : "+r"(R0), "+r"(R1), "+r"(R2), "+r"(R3)
      :: "memory", "x4", "x5", "x6", "x7", "x8", "x9", "x10", "x11", "x12",
         "x13", "x14", "x15", "x16", "x17");
    DEBUG ((DEBUG_ERROR, "D87 FW RC %x X1 %lx X2 %lu\n", (UINT32)R0, R1, R2));
  }
"""
    if os.environ.get('HES_D90') == '1' or os.environ.get('HES_D91') == '1' or os.environ.get('HES_D92') == '1' or os.environ.get('HES_D96') == '1' or os.environ.get('HES_D97') == '1' or os.environ.get('HES_D98') == '1':
        import subprocess
        assert os.environ.get('HES_UFS_D47') == '1'
        assert '"APSS_HM",            0x17000000, 0x02000000' in mm.read_text()
        assert '"AOSS",               0x0B000000, 0x04000000' in mm.read_text()
        def cells(node, prop):
            raw = subprocess.check_output(['fdtget', '-tx', r/'private/running.dtb', '/soc/'+node, prop])
            return [int(x, 16) for x in raw.split()]
        arb = 'arbiter@c400000'
        bus = arb + '/spmi@c426000'
        assert cells('qcom,wdt@17600000', 'reg') == [0,0x17600000,0,0x1000]
        assert cells(arb, 'qcom,ee') == [0]
        assert cells(arb, 'reg') == [0,0xc400000,0,0x3000,0,0xc900000,0,0x400000,0,0xc4c0000,0,0x400000,0,0xc403000,0,0x8000]
        assert cells(bus, 'reg')[-4:] == [0,0xc42a000,0,0x8000]
        pmic = bus + '/pmk8850@0'
        assert cells(pmic, 'reg') == [0,0]
        for n, addr in enumerate((0x7400, 0x7500)):
            node = pmic + f'/sdam@{addr:x}'
            assert cells(node, 'reg') == [addr]
            assert cells(node, 'phandle') == [cells('pmic-pon-log','nvmem')[n]]
        pon = (r/'hes/scripts/hes-pon-d90.inc').read_text()
        template = (r/'hes/scripts/hes-watchdog-d90.inc').read_text()
        if os.environ.get('HES_D91') == '1' or os.environ.get('HES_D92') == '1' or os.environ.get('HES_D96') == '1' or os.environ.get('HES_D97') == '1' or os.environ.get('HES_D98') == '1':
            from screen_d91 import install
            template = install(source, pon, template)
            if os.environ.get('HES_D92') == '1' or os.environ.get('HES_D96') == '1' or os.environ.get('HES_D97') == '1' or os.environ.get('HES_D98') == '1':
                from screen_d91 import single_layer
                template = single_layer(source, template)
                if os.environ.get('HES_D96') == '1' or os.environ.get('HES_D97') == '1' or os.environ.get('HES_D98') == '1':
                    imem = 'qcom,msm-imem@14680000'
                    assert cells(imem,'reg') == [0,0x14680000,0,0x1000]
                    assert cells(imem+'/restart_reason@65c','reg') == [0x65c,4]
                    cell = pmic+'/sdam@7100/restart@48'
                    assert cells(pmic+'/sdam@7100','reg') == [0x7100]
                    assert cells(cell,'reg') == [0x48,1] and cells(cell,'bits') == [1,7]
                    assert cells(cell,'phandle') == cells('reboot_reason','nvmem-cells')
                    source.write_text(source.read_text().replace('D92 ', 'D96 '))
                    rev = next(n for n in (98,97,96) if os.environ.get(f'HES_D{n}') == '1')
                    if rev >= 97:
                        source.write_text(source.read_text().replace('D96 ', f'D{rev} '))
                    template = (r/f'hes/scripts/hes-reasons-d{rev}.inc').read_text()
        else:
            anchor = '#include <Library/UefiBootServicesTableLib.h>'
            assert source.read_text().count(anchor) == 1
            source.write_text(source.read_text().replace(anchor, anchor+'\n'+pon))
        sample = template.replace('/* STATUS */', sample[sample.index('    register'):sample.index('    DEBUG')])
    elif os.environ.get('HES_D89') == '1':
        # APSS_HM already maps this HES page as device memory.
        assert os.environ.get('HES_UFS_D47') == '1'  # IoLib
        assert '17600000-17600fff : 17600000.qcom,wdt wdt-base' in (r/'private/iomem.txt').read_text()
        assert 'wdog: qcom,wdt@17600000 {' in (r/'private/running.dts').read_text()
        assert '"APSS_HM",            0x17000000, 0x02000000' in mm.read_text()
        inf.write_text(inf.read_text().replace('[Protocols]', '[Protocols]\n  gEfiWatchdogTimerArchProtocolGuid ## SOMETIMES_CONSUMES'))
        source.write_text('#include <Uefi.h>\n#include <Protocol/WatchdogTimer.h>\n'+source.read_text())
        template = (r/'hes/scripts/hes-watchdog-d89.inc').read_text()
        assert template.count('/* STATUS */') == 1
        sample = template.replace('/* STATUS */', sample[sample.index('    register'):sample.index('    DEBUG')])
    elif os.environ.get('HES_D88') == '1':
        sample = sample.replace('D87 FW RC', 'D88 FW %u RC').replace('(UINT32)R0, R1, R2', '(UINT32)Elapsed, (UINT32)R0, R1, R2')
        sample = r"""
  for (UINTN Elapsed = 0; Elapsed <= 55; ++Elapsed) {
    if (Elapsed != 0 && EFI_ERROR (gBS->Stall (1000000))) {
      DEBUG ((DEBUG_ERROR, "D88 STALL FAILED\n"));
      break;
    }
    if (Elapsed % 5 == 0 || Elapsed >= 35)
""" + sample + r"""
  }
  DEBUG ((DEBUG_ERROR, "D88 LEAVING PROBE\n"));
"""
    original = source.read_text()
    assert original.count(marker) == 1
    source.write_text(original.replace(marker, sample + marker))

if any(os.environ.get(f'HES_D{n}') == '1' for n in (93,94,95)):
    assert os.environ.get('HES_UFS_D47') == '1'
    assert '17600000-17600fff : 17600000.qcom,wdt wdt-base' in (r/'private/iomem.txt').read_text()
    anchor = 'STATIC\nEFI_STATUS\nAllocateWindow ('
    c = source.read_text()
    assert c.count(anchor) == c.count(marker) == 1
    revision = next(n for n in (95,94,93) if os.environ.get(f'HES_D{n}') == '1')
    code = (r/f'hes/scripts/hes-watchdog-d{revision}.inc').read_text()
    source.write_text(c.replace(anchor, code + anchor).replace(marker, '  HesRun93 ();\n'+marker))

if os.environ.get('HES_D110') == '1':
    assert os.environ.get('HES_UFS_D47') == '1'
    assert '"SMMU",               0x15000000, 0x00200000' in mm.read_text()
    before = '  DEBUG ((DEBUG_ERROR, "\\nExiting boot services.'
    code = source.read_text()
    assert code.count(before) == 1
    source.write_text(code.replace(before, (r/'hes/scripts/hes-route-d110.inc').read_text()+before))

if os.environ.get('HES_D111') == '1':
    assert os.environ.get('HES_D110') == '1'
    code = source.read_text()
    anchor = 'STATIC\nEFI_STATUS\nAllocateWindow ('
    entry = '  Status = gBS->LocateProtocol (&gUniXNULoaderProtocolGuid, NULL, &Existing);'
    late = '  DEBUG ((DEBUG_ERROR, "D110 FW S'
    assert code.count(anchor)==code.count(entry)==code.count(late)==1
    # Same read sequence as the late sample, with no console or delay at entry.
    body, sep, _ = (r/'hes/scripts/hes-route-d110.inc').read_text().partition(late)
    assert sep
    early = '''STATIC UINT32 mEarly[7];
STATIC VOID HesEarly (VOID)
''' + body + '''
  mEarly[0]=State; mEarly[1]=N; mEarly[2]=Slot;
  mEarly[3]=Ctrl; mEarly[4]=Fault; mEarly[5]=Smr; mEarly[6]=Route;
}
'''
    report = r'''  DEBUG ((DEBUG_ERROR, "D111 ENTRY S%u N%u SLOT %08x\n", mEarly[0], mEarly[1], mEarly[2]));
  DEBUG ((DEBUG_ERROR, "D111 CTRL %08x FAULT %08x\n", mEarly[3], mEarly[4]));
  DEBUG ((DEBUG_ERROR, "D111 SMR %08x S2CR %08x\n", mEarly[5], mEarly[6]));
'''
    source.write_text(code.replace(anchor,early+anchor).replace(entry,'  HesEarly ();\n'+entry).replace(late,report+late))

if os.environ.get('HES_D112') == '1':
    assert os.environ.get('HES_D111') == '1' and os.environ['HES_REV'] in ('112','113')
    from prepare_sec112 import install
    install(r, u, dst, source)
    if os.environ['HES_REV'] == '113':
        from prepare_sec112 import preserve_ufs
        preserve_ufs(u, dst, source)

if os.environ.get('HES_D115') == '1':
    assert os.environ.get('HES_D112') == '1' and os.environ['HES_REV'] == '113'
    from prepare_sec112 import replace_once
    anchor = 'STATIC UINT32 mEarly'
    replace_once(source, anchor, (r/'hes/scripts/map115.inc').read_text()+anchor)
    anchor = '              Run, Pending, After, High, Low));'
    replace_once(source, anchor, anchor+'\n'+(r/'hes/scripts/report115.inc').read_text())

if os.environ.get('HES_D116') == '1':
    assert os.environ.get('HES_D115') == '1'
    anchor = 'STATIC UINT32 mEarly'
    fixed = os.environ.get('HES_D124') == '1'
    if fixed: assert os.environ.get('HES_D118') == '1'
    prefix124 = '#define HES_FIXED124 0xBD210000ULL\n' if fixed else ''
    if os.environ.get('HES_D126') == '1':
        assert not fixed and os.environ.get('HES_D118') == '1'
        prefix124 = '#define HES_RANGE_MIN 0xBD220000ULL\n'
    replace_once(source, anchor, prefix124+(r/'hes/scripts/reserve116.inc').read_text()+anchor)
    anchor = '  UINT64                          ArgsAddress;'
    replace_once(source, anchor, anchor+'''
  EFI_PHYSICAL_ADDRESS Held116 = 0;
  UINT64 Queue116 = 0;
  UINT32 Check116 = 0;''')
    anchor = '      if (Result == 8) {\n        UINT64 End = D.PhysicalStart'
    # Print D115 before refreshing the map, then reserve from that snapshot.
    end = '                (UINT32)(End >> 32), (UINT32)End));\n      }'
    replace_once(source, end, end+'\n'+(r/'hes/scripts/report116.inc').read_text())
    anchor = '  DEBUG ((DEBUG_ERROR, "D110 FW S'
    replace_once(source, anchor, r'''  DEBUG ((DEBUG_ERROR, "D116 HOLD S%u BASE %08x SIZE 00010000\n", Check116, (UINT32)Held116));
''' + anchor)
    anchor = '    Status = gBS->ExitBootServices (mImage, Key);'
    replace_once(source, anchor, '''    // No boot services between the accepted memory map and handoff.
    if (Held116 && HesRange116 (Map, MapSize, Stride, Address, WindowSize,
                                Queue116, Held116) != Held116) {
      if (Attempt == 0) { Status = EFI_LOAD_ERROR; goto Fail; }
      CpuDeadLoop ();
    }
''' + anchor)
    anchor = 'Fail:\n  if (Root != NULL)'
    replace_once(source, anchor, 'Fail:\n  if (Held116) { gBS->FreePages (Held116, 16); }\n  if (Root != NULL)')

if os.environ.get('HES_D117') == '1':
    assert os.environ.get('HES_D116') == '1'
    anchor = '  DEBUG ((DEBUG_ERROR, "D116 HOLD S'
    replace_once(source, anchor, '''  if (Check116 == 8 && Held116 != 0) {
    UINTN Used = AsciiStrLen (Args->CommandLine);
    if (AsciiStrStr (Args->CommandLine, "heshold117=") != NULL ||
        sizeof (Args->CommandLine) - Used < sizeof (" heshold117=2048")) {
      Status = EFI_BAD_BUFFER_SIZE;
      goto Fail;
    }
    AsciiSPrint (Args->CommandLine + Used, sizeof (Args->CommandLine) - Used,
                 " heshold117=%u", (UINT32)(1 + ((Held116 - 0xB8000000ULL) >> 16)));
  }
''' + anchor)

if os.environ.get('HES_D118') == '1':
    assert os.environ.get('HES_D117') == '1'
    anchor = '  if (Check116 == 8 && Held116 != 0) {'
    replace_once(source, anchor, (r/'hes/scripts/mark118.inc').read_text()+anchor)

if os.environ.get('HES_EXIT_RECORD') == '1':
    assert os.environ.get('HES_D118') == '1'
    anchor = '    Status = gBS->ExitBootServices (mImage, Key);\n    if (!EFI_ERROR (Status)) {'
    replace_once(source, '// Inventory only. Do not start controllers, issue I/O or modify media.', '  UINT32 BlockProbe = 0x0FFFFFFFU;\n  UINT32 HostProbe = 8;\n  UINT32 PathProbe = 8;\n  UINT32 ImageProbe = 8;')
    replace_once(driver/'DarwinBoot.inf','[Packages]','[Packages]\n  MdeModulePkg/MdeModulePkg.dec\n  QcomPkg/QcomPkg.dec')
    replace_once(driver/'DarwinBoot.inf','[Guids]','[Guids]\n  gEfiUfsRPMBGuid'+''.join(f'\n  gEfiUfsLU{i}Guid' for i in range(8)))
    replace_once(driver/'DarwinBoot.inf','[Protocols]','[Protocols]\n  gEfiDevicePathProtocolGuid\n  gEdkiiUfsHostControllerProtocolGuid\n  gEfiUfsDeviceConfigProtocolGuid\n  gEfiExtScsiPassThruProtocolGuid')
    scan_anchor = '  EFI_STATUS Scan = gBS->LocateHandleBuffer (ByProtocol, &gEfiBlockIoProtocolGuid'
    replace_once(source, scan_anchor, (r/'hes/scripts/block_identity.inc').read_text()+(r/'hes/scripts/ufs_opens.inc').read_text()+(r/'hes/scripts/ufs_paths.inc').read_text()+(r/'hes/scripts/loaded_images.inc').read_text()+scan_anchor)
    replace_once(source, '      if (Handles[I] == Request->Volume) { continue; }', (r/'hes/scripts/block_volume.inc').read_text())
    inv_anchor = '  DEBUG ((DEBUG_ERROR, "D45 BLK'
    replace_once(source, inv_anchor, (r/'hes/scripts/block_count.inc').read_text()+inv_anchor)
    raw_anchor = '    // No boot service runs between this map and ExitBootServices, so the records and the tables describe the'
    replace_once(source, raw_anchor, (r/'hes/scripts/raw_queues.inc').read_text()+(r/'hes/scripts/runtime_overlap.inc').read_text()+raw_anchor)
    replace_once(source, anchor, (r/'hes/scripts/exit_record.inc').read_text()+anchor+'\n'+(r/'hes/scripts/exit_commit.inc').read_text())

if os.environ.get('HES_D125') == '1':
    assert os.environ.get('HES_D124') == '1'
    anchor = '  UINT32 Check116 = 0;'
    replace_once(source, anchor, anchor+'\n  UINT32 Diag125 = 0x5100FF00U;')
    anchor = '      DEBUG ((DEBUG_ERROR, "D115 MAP S%u'
    replace_once(source, anchor, (r/'hes/scripts/diag125.inc').read_text()+anchor)
    anchor = '  DEBUG ((DEBUG_ERROR, "D116 HOLD S'
    replace_once(source, anchor, '''  {
    UINTN Used125 = AsciiStrLen (Args->CommandLine);
    if (AsciiStrStr (Args->CommandLine, "hesdiag125=") == NULL &&
        sizeof (Args->CommandLine) - Used125 >= sizeof (" hesdiag125=2147483647")) {
      AsciiSPrint (Args->CommandLine + Used125, sizeof (Args->CommandLine) - Used125,
                   " hesdiag125=%u", Diag125 | Check116);
    }
  }
''' + anchor)

if os.environ.get('HES_D127') == '1':
    assert os.environ.get('HES_D126') == '1'
    anchor = 'STATIC UINT32 mEarly'
    replace_once(source, anchor, (r/'hes/scripts/free127.inc').read_text()+anchor)
    anchor = '  UINT32 Check116 = 0;'
    replace_once(source, anchor, anchor+'\n  UINT32 Info127=0, Bounds127=0;')
    anchor = '      DEBUG ((DEBUG_ERROR, "D115 MAP S%u'
    replace_once(source, anchor, (r/'hes/scripts/report127.inc').read_text()+anchor)
    anchor = '  if (Check116 == 8 && Held116 != 0) {\n    UINTN Used118'
    replace_once(source, anchor, '''  {
    UINTN N127=AsciiStrLen(Args->CommandLine);
    if (Info127 && sizeof(Args->CommandLine)-N127 >= sizeof(" hesinfo127=2147483647 hesbound127=2147483647 hestag118=2147483647 heshold117=2048")) {
      AsciiSPrint(Args->CommandLine+N127,sizeof(Args->CommandLine)-N127,
                  " hesinfo127=%u hesbound127=%u",Info127,Bounds127);
    }
  }
''' + anchor)

if os.environ.get('HES_D135') == '1':
    assert os.environ.get('HES_D126') == '1' and os.environ['HES_REV'] == '113'
    from prepare_usb135 import install_usb135
    install_usb135(r, dst, source)

if os.environ.get('HES_D136') == '1':
    assert os.environ.get('HES_D135') == '1'
    sec136 = dst/'Sec112/Sec.c'
    for path in (sec136,source):
        anchor='STATIC EFI_GUID mUsb135Guid'
        replace_once(path,anchor,'''STATIC EFI_GUID mCb136Guid = {
  0xd1364a21, 0x1eeb, 0x44be, {0x97,0x33,0xb4,0x8a,0x26,0x4c,0x17,0x50}
};
'''+anchor)
    anchor='STATIC VOID\nHesSecCapture'
    replace_once(sec136,anchor,(r/'hes/scripts/cb136.inc').read_text()+anchor)
    replace_once(sec136,'  PlatformInitialize ();','''  UINT32 Cb136[2];
  Cb136[0] = HesCb136 (Usb135[0], Usb135[0], 0);
  PlatformInitialize ();''')
    anchor='  Usb135[1] = HesUsb135 ();'
    replace_once(sec136,anchor,anchor+'\n  Cb136[1] = HesCb136 (Usb135[1], Usb135[0], 1);')
    anchor='  BuildGuidDataHob (&mUsb135Guid, Usb135, sizeof (Usb135));'
    replace_once(sec136,anchor,anchor+'\n  BuildGuidDataHob (&mCb136Guid, Cb136, sizeof (Cb136));')
    anchor='  DEBUG ((DEBUG_ERROR, "D110 CTRL '
    replace_once(source,anchor,'''  {
    VOID *H = GetFirstGuidHob (&mCb136Guid);
    UINTN N = AsciiStrLen (Args->CommandLine);
    if (H != NULL && GET_GUID_HOB_DATA_SIZE (H) == 8 &&
        AsciiStrStr (Args->CommandLine, "cb136") == NULL &&
        sizeof (Args->CommandLine) - N >= sizeof (" cb136a=999999 cb136b=999999")) {
      CONST UINT32 *W = GET_GUID_HOB_DATA (H);
      if (W[0] <= 0x8FFFF && W[1] <= 0x8FFFF)
        AsciiSPrint (Args->CommandLine + N, sizeof (Args->CommandLine) - N,
                     " cb136a=%u cb136b=%u", W[0], W[1]);
    }
  }
'''+anchor)

passive_release = os.environ.get('HES_PASSIVE_RELEASE') == '1'
joint = os.getenv('HES_JOINT_USB') == '1'
if joint:
    assert passive_release and all(os.getenv('HES_'+k)=='1' for k in ('EXIT_RECORD','RAM_RETURN','D136','D139','D153'))
    passive_release=False  # use the CB136 HOB anchor for the same detach library
if passive_release or os.environ.get('HES_D139') == '1':
    if passive_release:
        assert os.environ.get('HES_EXIT_RECORD') == '1' and os.environ.get('HES_D136') != '1'
        assert os.environ.get('HES_RAM_RETURN') == '1' and os.environ['HES_REV']=='113'
        sec136 = dst/'Sec112/Sec.c'
    else:
        assert os.environ.get('HES_D136') == '1'
    import shutil
    lib139=dst/'Detach139'
    shutil.copytree(u/'Silicon/Qualcomm/QcomPkg/Library/ArmSmmuDetachLib',lib139,dirs_exist_ok=True)
    replace_once(dst/'D112QcomPkg.dsc.inc','QcomPkg/Library/ArmSmmuDetachLib/ArmSmmuDetachLib.inf',
                 'hesPkg/Detach139/ArmSmmuDetachLib.inf')
    c139=lib139/'ArmSmmuDetachLib.c'
    replace_once(c139,'VOID\nArmSmmuDetachAll (','UINT32 gHesRelease139;\nVOID\nArmSmmuDetachAll (')
    replace_once(c139,'  UINT32 ContextBank[16];','  gHesRelease139 = 0;\n  UINT32 ContextBank[16];')
    replace_once(c139,'    ArmSmmuFreeContextBank (i);','''    ArmSmmuFreeContextBank (i);
    if (i == 0 || i == 3) gHesRelease139 |= 1U << i;''')
    replace_once(c139,'  ArmSmmuDetachAll (SkipStreams, SkipStreamCount);','''  ArmSmmuDetachAll (SkipStreams, SkipStreamCount);
  if (SmmuDevice.BaseAddress == 0x15000000 && Id1 == 0x60000051)
    gHesRelease139 |= 0x13900;''')
    for path in (sec136,source):
        anchor='STATIC EFI_GUID mCb136Guid' if not passive_release else '#include "HesSec112.h"'
        replace_once(path,anchor,'''STATIC EFI_GUID mRelease139Guid = {
  0xd1394a21, 0x1eeb, 0x44be, {0x97,0x33,0xb4,0x8a,0x26,0x4c,0x17,0x50}
};
'''+anchor)
    anchor='  PlatformInitialize ();'
    replace_once(sec136,anchor,'''  extern UINT32 gHesRelease139;
  gHesRelease139 = 0;
  PlatformInitialize ();
  UINT32 Release139[2] = {gHesRelease139, ~gHesRelease139};''')
    anchor='  BuildGuidDataHob (&mCb136Guid, Cb136, sizeof (Cb136));'
    if passive_release: anchor='  BuildGuidDataHob (&mHesSecGuid, &Samples, sizeof (Samples));'
    replace_once(sec136,anchor,anchor+'\n  BuildGuidDataHob (&mRelease139Guid, Release139, sizeof (Release139));')
    anchor='  DEBUG ((DEBUG_ERROR, "D110 SMR '
    replace_once(source,anchor,'''  {
    VOID *H = GetFirstGuidHob (&mRelease139Guid);
    UINTN N = AsciiStrLen (Args->CommandLine);
    if (H != NULL && GET_GUID_HOB_DATA_SIZE (H) == 8 &&
        AsciiStrStr (Args->CommandLine, "rel139") == NULL &&
        sizeof (Args->CommandLine) - N >= sizeof (" rel139=999999")) {
      CONST UINT32 *W = GET_GUID_HOB_DATA (H);
      if (W[0] == ~W[1] && (W[0] & ~9U) == 0x13900)
        AsciiSPrint (Args->CommandLine + N, sizeof (Args->CommandLine) - N,
                     " rel139=%u", W[0]);
    }
  }
'''+anchor)

if os.environ.get('HES_D153') == '1':
    assert os.environ.get('HES_D139') == '1'
    for path in (sec136,source):
        anchor='STATIC EFI_GUID mRelease139Guid'
        replace_once(path,anchor,'''STATIC EFI_GUID mPlan153Guid = {
  0xd1534a21, 0x1eeb, 0x44be, {0x97,0x33,0xb4,0x8a,0x26,0x4c,0x17,0x50}
};
'''+anchor)
    anchor='  BuildGuidDataHob (&mRelease139Guid, Release139, sizeof (Release139));'
    replace_once(sec136,anchor,anchor+'''
  // HES software reservation request only. No SMMU writes or ownership grant.
  if (Release139[0] == 0x13908 && Usb135[0] == 0x80303 && Usb135[1] == 0x4FFFF &&
      Cb136[0] == 0x80010 && Cb136[1] == 0x8FF10) {
    UINT32 Plan153[4] = {0x15000000, 0x40, 3, 0x13908};
    BuildGuidDataHob (&mPlan153Guid, Plan153, sizeof (Plan153));
  }''')
    anchor='  DEBUG ((DEBUG_ERROR, "D110 SMR %08x S2CR %08x\\n", Smr, Route));'
    replace_once(source,anchor,anchor+'''
  {
    VOID *H = GetFirstGuidHob (&mPlan153Guid);
    UINTN N = AsciiStrLen (Args->CommandLine);
    if (H != NULL && GET_GUID_HOB_DATA_SIZE (H) == 16 &&
        AsciiStrStr (Args->CommandLine, "plan153") == NULL &&
        sizeof (Args->CommandLine) - N >= sizeof (" plan153=832")) {
      CONST UINT32 *W = GET_GUID_HOB_DATA (H);
      if (W[0] == 0x15000000 && W[1] == 0x40 && W[2] == 3 && W[3] == 0x13908 &&
          mEntry135 == 0x4FFFF && HesUsb135 () == 0x4FFFF)
        AsciiSPrint (Args->CommandLine + N, sizeof (Args->CommandLine) - N,
                     " plan153=%u", (W[2] << 8) | W[1]);
    }
  }''')

if os.environ.get('HES_D156') == '1':
    assert os.environ.get('HES_D153') == '1'
    for path in (sec136,source):
        anchor='STATIC EFI_GUID mPlan153Guid'
        replace_once(path,anchor,'''STATIC EFI_GUID mPre156Guid = {
  0xd1564a21, 0x1eeb, 0x44be, {0x97,0x33,0xb4,0x8a,0x26,0x4c,0x17,0x50}
};
'''+anchor)
    anchor='  extern UINT32 gHesRelease139;'
    replace_once(sec136,anchor,'''  UINT32 Pre156[6] = {0};
  BOOLEAN Stable156 = Usb135[0] == 0x80303 && Cb136[0] == 0x80010;
  CONST UINTN Addr156[] = {0x1500100C,0x1500180C,0x15083000,0x15083010,0x15083038,0x1508303C};
  for (UINT32 Pass = 0; Stable156 && Pass < 2; Pass++) {
    if (HesUsb135 () != 0x80303) { Stable156 = FALSE; break; }
    for (UINT32 I = 0; I < 6; I++) {
      UINT32 Value = MmioRead32 (Addr156[I]);
      if (Value == MAX_UINT32 || (Pass && Pre156[I] != Value)) { Stable156 = FALSE; break; }
      Pre156[I] = Value;
    }
  }
  Stable156 = Stable156 && HesCb136 (Usb135[0], Usb135[0], 0) == 0x80010;
'''+anchor)
    anchor='    BuildGuidDataHob (&mPlan153Guid, Plan153, sizeof (Plan153));'
    replace_once(sec136,anchor,anchor+'\n    if (Stable156) BuildGuidDataHob (&mPre156Guid, Pre156, sizeof (Pre156));')
    anchor='  for (UINTN I = 0; I < 15; ++I) gBS->Stall (1000000);'
    replace_once(source,anchor,'''  {
    VOID *H = GetFirstGuidHob (&mPre156Guid);
    UINTN N = AsciiStrLen (Args->CommandLine);
    if (H != NULL && GET_GUID_HOB_DATA_SIZE (H) == 24 &&
        AsciiStrStr (Args->CommandLine, "pre156") == NULL &&
        sizeof (Args->CommandLine) - N >= 128) {
      CONST UINT32 *W = GET_GUID_HOB_DATA (H);
      AsciiSPrint (Args->CommandLine + N, sizeof (Args->CommandLine) - N,
                   " pre156a=0x%x pre156b=0x%x pre156c=0x%x pre156d=0x%x pre156e=0x%x pre156f=0x%x",
                   W[0],W[1],W[2],W[3],W[4],W[5]);
    }
  }
'''+anchor)

if os.environ.get('HES_D159') == '1':
    assert os.environ.get('HES_D156') == '1'
    for path in (sec136,source):
        anchor='STATIC EFI_GUID mPre156Guid'
        replace_once(path,anchor,'''STATIC EFI_GUID mProbe159Guid = {
  0xd1594a21, 0x1eeb, 0x44be, {0x97,0x33,0xb4,0x8a,0x26,0x4c,0x17,0x50}
};
'''+anchor)
    anchor='STATIC\nVOID\nSecMain (VOID)'
    replace_once(sec136,anchor,(r/'hes/scripts/cb159.inc').read_text()+'\n'+anchor)
    anchor='  extern UINT32 gHesRelease139;'
    replace_once(sec136,anchor,'''  UINT32 State159 = 0;
  if (Stable156 && Pre156[0]==0x1F000 && Pre156[1]==1 && Pre156[2]==0xE0 &&
      Pre156[3]==0x60 && !Pre156[4] && !Pre156[5]) {
    State159 = MmioRead64 (0x15083020) ? 0x100 : 0x200;
    if (MmioRead64 (0x15083028)) State159 |= 0x400;
  }
'''+anchor)
    anchor='  // Build CPU HOB'
    replace_once(sec136,anchor,'''  if (State159 && Release139[0]==0x13908 && Usb135[1]==0x4FFFF && Cb136[1]==0x8FF10) {
    STATIC EFI_GUID Scratch159 = {0xd1594a22,0x1eeb,0x44be,{0x97,0x33,0xb4,0x8a,0x26,0x4c,0x17,0x50}};
    VOID *Buf159 = BuildGuidHob (&Scratch159, 8192);
    if (Buf159 != NULL) {
      ZeroMem (Buf159,8192);
      WriteBackDataCacheRange (Buf159,8192);
      State159 |= HesProbe159 (((UINT64)(UINTN)Buf159 + 4095) & ~4095ULL);
    } else State159 |= 1;
  }
  UINT32 Result159[2] = {State159,~State159};
  BuildGuidDataHob (&mProbe159Guid, Result159, sizeof (Result159));
'''+anchor)
    anchor='  {\n    VOID *H = GetFirstGuidHob (&mPre156Guid);'
    replace_once(source,anchor,'''  {
    VOID *H = GetFirstGuidHob (&mProbe159Guid);
    UINTN N = AsciiStrLen (Args->CommandLine);
    if (H && GET_GUID_HOB_DATA_SIZE (H)==8 && AsciiStrStr (Args->CommandLine,"cb159")==NULL &&
        sizeof (Args->CommandLine)-N >= sizeof (" cb159=9999")) {
      CONST UINT32 *W = GET_GUID_HOB_DATA (H);
      if (W[0]==~W[1] && W[0]<2048)
        AsciiSPrint (Args->CommandLine+N,sizeof (Args->CommandLine)-N," cb159=%u",W[0]);
    }
  }
'''+anchor)

if os.environ.get('HES_D165') == '1':
    assert os.environ.get('HES_D159') == '1'
    anchor='STATIC UINT32 mEntry135;'
    helpers=(r/'hes/scripts/cb159.inc').read_text().replace('// SEC only, after the platform detach, before DXE.', '// DarwinBoot, before the final memory map.')
    replace_once(source,anchor,anchor+'\n#include <Library/CacheMaintenanceLib.h>\n'+helpers+'\n'+(r/'hes/scripts/high165.inc').read_text())
    inf165=driver/'DarwinBoot.inf'
    if 'CacheMaintenanceLib' not in inf165.read_text():
        replace_once(inf165,'  IoLib','  IoLib\n  CacheMaintenanceLib')
    replace_once(source,'sizeof (" cb159=9999")','sizeof (" cb159=999999")')
    replace_once(source,'" cb159=%u",W[0]);','" cb159=%u",W[0] | (HesHigh165 (W[0]) << 12));')

if os.environ.get('HES_D166') == '1':
    assert os.environ.get('HES_D165') == '1'
    replace_once(source,(r/'hes/scripts/high165.inc').read_text(),(r/'hes/scripts/high166.inc').read_text())
    anchor='  Layout->Used = ALIGN_VALUE (Layout->Policy + PolicySize, SIZE_16KB) - Address;'
    replace_once(source,anchor,anchor+'''
  if (Layout->Used > MAX_UINT64 - SIZE_16KB) {
    Layout->Used = MAX_UINT64;
  } else {
    Layout->Used += SIZE_16KB;
  }''')
    replace_once(source,'HesHigh165 (W[0])','HesHigh166 (W[0], Address, Allocated, Layout.Used)')

if os.environ.get('HES_D167') == '1':
    assert os.environ.get('HES_D166') == '1'
    replace_once(source,(r/'hes/scripts/high166.inc').read_text(),(r/'hes/scripts/high167.inc').read_text())
    replace_once(source,'Layout->Used += SIZE_16KB;', 'Layout->Used += SIZE_32KB;')
    replace_once(source,'Layout->Used > MAX_UINT64 - SIZE_16KB','Layout->Used > MAX_UINT64 - SIZE_32KB')
    replace_once(source,'HesHigh166 (W[0]', 'HesHigh167 (W[0]')

if os.environ.get('HES_D168') == '1':
    assert os.environ.get('HES_D167') == '1'
    baseline=(r/'hes/scripts/cb159.inc').read_text()
    guard=baseline.split('STATIC UINT32 HesProbe159')[0].replace('HesIdle159','HesDetached168')
    guard=guard.replace('MmioRead32 (C+0x10)==0x60 && MmioRead32 (C+0x30)==0 &&','').replace('MmioRead32 (C+0x38)==0 && ','')
    assert all(x not in guard for x in ('C+0x10','C+0x30','C+0x38'))
    original=(r/'hes/scripts/high167.inc').read_text()
    high=original.replace('HesProbe159 (Page)','HesContext168 (Page)').replace('return 0x98;', 'return 0xA8;')
    replace_once(source,original,guard+(r/'hes/scripts/context168.inc').read_text()+high)
    # The SEC copy still performs the D159 low-page trial.
    replace_once(source,baseline[baseline.index('STATIC UINT32 HesProbe159'):],'')

if os.environ.get('HES_D169') == '1':
    assert os.environ.get('HES_D168') == '1'
    original=(r/'hes/scripts/context168.inc').read_text()
    replace_once(source,original,(r/'hes/scripts/context169.inc').read_text())
    replace_once(source,'sizeof (" cb159=999999")','sizeof (" cb159=999999 t169=0xFFFFFFFF")')
    anchor='''      if (W[0]==~W[1] && W[0]<2048)
        AsciiSPrint (Args->CommandLine+N,sizeof (Args->CommandLine)-N," cb159=%u",W[0] | (HesHigh167 (W[0], Address, Allocated, Layout.Used) << 12));'''
    replace_once(source,anchor,'''      if (W[0]==~W[1] && W[0]<2048) {
        UINT32 R169 = HesHigh167 (W[0], Address, Allocated, Layout.Used);
        AsciiSPrint (Args->CommandLine+N,sizeof (Args->CommandLine)-N," cb159=%u t169=0x%x",W[0] | (R169 << 12),mRead169);
      }''')

if os.environ.get('HES_D170') == '1':
    assert os.environ.get('HES_D169') == '1'
    original=(r/'hes/scripts/context169.inc').read_text()
    ctx=original.replace('// Disabled CB3 only. Never write SCTLR, CBAR, ASID or stream routing.',
                         '// Detached CB3, SCTLR.M readback only. No stream attachment.')
    anchor='  while (Done) {'
    assert ctx.count(anchor)==1
    replace_once(source,original,ctx.replace(anchor,(r/'hes/scripts/enable170.inc').read_text()+anchor))
    replace_once(source,'  return 0xA8;', '  return 0xB8;')

if os.environ.get('HES_D171') == '1':
    assert os.environ.get('HES_D170') == '1'
    if 'TimerLib' not in inf.read_text():
        replace_once(inf,'  IoLib','  IoLib\n  TimerLib')
    replace_once(source,'#include <Library/IoLib.h>','#include <Library/IoLib.h>\n#include <Library/TimerLib.h>')
    anchor='STATIC UINT32 HesContext168 (UINT64 Page)'
    replace_once(source,anchor,(r/'hes/scripts/sync171.inc').read_text()+'\n'+anchor)
    anchor='  // No stream is attached. Leave all other SCTLR bits unchanged.'
    replace_once(source,anchor,'''  if (Result==0x88) {
    if (!HesGuard169 (Seen)) return 4;
    UINT32 Before=HesSync171 ();
    if (Before) Result=0x40+Before;
  }
'''+anchor)
    anchor='    if (First!=0xE1 || Second!=0xE1) Result=0x30;'
    replace_once(source,anchor,anchor+'''
    UINT32 After=HesSync171 ();
    if (After) Result=0x50+After;''')
    replace_once(source,'  return 0xB8;', '  return 0xC8;')

if os.environ.get('HES_D172') == '1':
    assert os.environ.get('HES_D171') == '1'
    replace_once(source,'  for (UINTN I = 0; I < 15; ++I) gBS->Stall (1000000);',
                 '  // D172 end of firmware diagnostics')

if os.environ.get('HES_D181') == '1':
    assert os.environ.get('HES_D172') == '1'
    replace_once(c139,'UINT32 gHesRelease139;', 'UINT32 gHesRelease139;\nUINT32 gFreed181[3];')
    anchor='    ArmSmmuFreeContextBank (i);'
    replace_once(c139,anchor,anchor+'\n    if (i<81) gFreed181[i/32] |= 1U << (i%32);')
    for path in (sec136,source):
        anchor='STATIC EFI_GUID mProbe159Guid'
        replace_once(path,anchor,'''STATIC EFI_GUID mRetained181Guid = {
  0xd1814a21, 0x1eeb, 0x44be, {0x97,0x33,0xb4,0x8a,0x26,0x4c,0x17,0x50}
};
'''+anchor)
    anchor='STATIC\nVOID\nSecMain (VOID)'
    replace_once(sec136,anchor,(r/'hes/scripts/retained181.inc').read_text()+'\n'+anchor)
    anchor='  gHesRelease139 = 0;'
    replace_once(sec136,anchor,anchor+'''
  extern UINT32 gFreed181[3];
  ZeroMem (gFreed181, 3*sizeof(UINT32));''')
    anchor='  // Build CPU HOB'
    replace_once(sec136,anchor,'''  if (Release139[0]==0x13908 && Usb135[1]==0x4FFFF && Cb136[1]==0x8FF10) {
    UINT32 V181 = HesRetained181 (gFreed181);
    UINT32 R181[2] = {0x1810000U | V181, ~(0x1810000U | V181)};
    BuildGuidDataHob (&mRetained181Guid,R181,sizeof (R181));
  }
'''+anchor)
    anchor='  // D172 end of firmware diagnostics'
    replace_once(source,anchor,anchor+'''
  {
    VOID *H = GetFirstGuidHob (&mRetained181Guid);
    UINTN N = AsciiStrLen (Args->CommandLine);
    if (H && GET_GUID_HOB_DATA_SIZE (H)==8 && AsciiStrStr (Args->CommandLine,"ret181")==NULL &&
        sizeof (Args->CommandLine)-N >= sizeof (" ret181=0xFFFFFFFF")) {
      CONST UINT32 *W = GET_GUID_HOB_DATA (H);
      if (W[0]==~W[1] && (W[0]&0xFFFFF800U)==0x1810000U)
        AsciiSPrint (Args->CommandLine+N,sizeof (Args->CommandLine)-N," ret181=0x%x",W[0]);
    }
  }''')

if os.environ.get('HES_D182') == '1':
    assert os.environ.get('HES_D172') == '1'
    replace_once(c139,'UINT32 gHesRelease139;', 'UINT32 gHesRelease139;\nUINT32 gFreed182[3];')
    anchor='    ArmSmmuFreeContextBank (i);'
    replace_once(c139,anchor,anchor+'\n    if (i<81) gFreed182[i/32] |= 1U << (i%32);')
    for path in (sec136,source):
        anchor='STATIC EFI_GUID mProbe159Guid'
        replace_once(path,anchor,'''STATIC EFI_GUID mRetained182Guid = {
  0xd1824a21, 0x1eeb, 0x44be, {0x97,0x33,0xb4,0x8a,0x26,0x4c,0x17,0x50}
};
'''+anchor)
    anchor='STATIC\nVOID\nSecMain (VOID)'
    replace_once(sec136,anchor,(r/'hes/scripts/retained182.inc').read_text()+'\n'+anchor)
    anchor='  gHesRelease139 = 0;'
    replace_once(sec136,anchor,anchor+'''
  extern UINT32 gFreed182[3];
  ZeroMem (gFreed182, 3*sizeof(UINT32));''')
    anchor='  // Build CPU HOB'
    replace_once(sec136,anchor,'''  if (Release139[0]==0x13908 && Usb135[1]==0x4FFFF && Cb136[1]==0x8FF10) {
    UINT32 V182 = HesRetained182 (gFreed182);
    UINT32 R182[2] = {0x52000000U | V182, ~(0x52000000U | V182)};
    BuildGuidDataHob (&mRetained182Guid,R182,sizeof (R182));
  }
'''+anchor)
    anchor='  // D172 end of firmware diagnostics'
    replace_once(source,anchor,anchor+'''
  {
    VOID *H = GetFirstGuidHob (&mRetained182Guid);
    UINTN N = AsciiStrLen (Args->CommandLine);
    if (H && GET_GUID_HOB_DATA_SIZE (H)==8 && AsciiStrStr (Args->CommandLine,"ret182")==NULL &&
        sizeof (Args->CommandLine)-N >= sizeof (" ret182=0xFFFFFFFF")) {
      CONST UINT32 *W = GET_GUID_HOB_DATA (H);
      if (W[0]==~W[1] && (W[0]&0xFE000000U)==0x52000000U)
        AsciiSPrint (Args->CommandLine+N,sizeof (Args->CommandLine)-N," ret182=0x%x",W[0]);
    }
  }''')

if joint or os.environ.get('HES_D183') == '1':
    assert joint or os.environ.get('HES_D172') == '1'
    replace_once(c139,'UINT32 gHesRelease139;', 'UINT32 gHesRelease139;\nUINT32 gFreed183[3];')
    anchor='    ArmSmmuFreeContextBank (i);'
    replace_once(c139,anchor,anchor+'\n    if (i<81) gFreed183[i/32] |= 1U << (i%32);')
    for path in (sec136,source):
        anchor='STATIC EFI_GUID mPlan153Guid' if joint else 'STATIC EFI_GUID mProbe159Guid'
        replace_once(path,anchor,'''STATIC EFI_GUID mRetained183Guid = {
  0xd1834a21, 0x1eeb, 0x44be, {0x97,0x33,0xb4,0x8a,0x26,0x4c,0x17,0x50}
};
'''+anchor)
    anchor='STATIC\nVOID\nSecMain (VOID)'
    replace_once(sec136,anchor,(r/'hes/scripts/retained183.inc').read_text()+'\n'+anchor)
    anchor='  gHesRelease139 = 0;'
    replace_once(sec136,anchor,anchor+'''
  extern UINT32 gFreed183[3];
  ZeroMem (gFreed183, 3*sizeof(UINT32));''')
    anchor='  // Build CPU HOB'
    replace_once(sec136,anchor,'''  if (Release139[0]==0x13908 && Usb135[1]==0x4FFFF && Cb136[1]==0x8FF10) {
    UINT32 Modes183;
    UINT32 V183 = HesRetained183 (gFreed183,&Modes183);
    UINT32 R183[4] = {0x52000000U | V183, ~(0x52000000U | V183),Modes183,~Modes183};
    BuildGuidDataHob (&mRetained183Guid,R183,sizeof (R183));
  }
'''+anchor)
    anchor='  DEBUG ((DEBUG_ERROR, "D110 SMR %08x S2CR %08x\\n", Smr, Route));' if joint else '  // D172 end of firmware diagnostics'
    replace_once(source,anchor,anchor+'''
  {
    VOID *H = GetFirstGuidHob (&mRetained183Guid);
    UINTN N = AsciiStrLen (Args->CommandLine);
    if (H && GET_GUID_HOB_DATA_SIZE (H)==16 && AsciiStrStr (Args->CommandLine,"ret183")==NULL && AsciiStrStr (Args->CommandLine,"mod183")==NULL &&
        sizeof (Args->CommandLine)-N >= sizeof (" ret183=0xFFFFFFFF mod183=0xFFFFFFFF")) {
      CONST UINT32 *W = GET_GUID_HOB_DATA (H);
      if (W[0]==~W[1] && W[2]==~W[3] && (W[2]>>24)==0x54 && (W[0]&0xFE000000U)==0x52000000U)
        AsciiSPrint (Args->CommandLine+N,sizeof (Args->CommandLine)-N," ret183=0x%x mod183=0x%x",W[0],W[2]);
    }
  }''')

if os.getenv('HES_QUIET_BOOT')=='1':
    # The menu draws before checking timeout=0. Skip only the initial
    # countdown in the HES build, keeping interactive recovery on failure.
    quietlib=dst/'HesQuietLib'
    shutil.copytree(r/'upstream/package/UniXNUPkg/Library/UniXNULib',quietlib,dirs_exist_ok=True)
    replace_once(dsc,'UniXNULib|UniXNUPkg/Library/UniXNULib/UniXNULib.inf',
                 'UniXNULib|hesPkg/HesQuietLib/UniXNULib.inf')
    replace_once(quietlib/'Menu.c','  Count    = Config->EntryCount;',
        '  if (Countdown && Config->DefaultIndex < Config->EntryCount) {\n'
        '    return Config->DefaultIndex;\n  }\n  Count    = Config->EntryCount;')
    entry=dst/'DarwinBoot/Entry.S'
    asm=entry.read_text()
    start=asm.index('  // Paint and flush a 24x24 green square')
    end=asm.index('  add x5, x2, x3',start)
    assert 'str w12, [x11, x13]' in asm[start:end]
    entry.write_text(asm[:start]+asm[end:])
    boot=dst/'DarwinBoot/DarwinBoot.c'
    text=boot.read_text()
    sig='DiagDraw (CONST CHAR16 *Text, UINTN Row)\n{'
    assert text.count(sig)==1
    text=text.replace(sig,sig+'\n  return; // HES quiet diagnostic overlay')
    # Leave the firmware error path and USB capture intact.
    import re
    text=re.sub(r'(?m)^(\s*)Print \(L"DARWINBOOT:',r'\1if (FALSE) Print (L"DARWINBOOT:',text)
    boot.write_text(text)

if os.getenv('HES_UFS_WIDE')=='1':
    # Keep HES116_SIZE and the original exit record at their old offsets.
    # Allocate and revalidate the whole larger reservation or retry at 64 KiB.
    assert os.getenv('HES_QUIET_BOOT')=='1' and os.getenv('HES_D126')=='1'
    boot=dst/'DarwinBoot/DarwinBoot.c'
    t=boot.read_text()
    a=t.index('STATIC UINT64\nHesRange116 (')
    b=t.index('  return Pick;\n}',a)
    t=t[:a]+'STATIC UINT64 mPoolSize = 0x80000ULL;\n'+t[a:b].replace('HES116_SIZE','mPoolSize')+t[b:]
    report=(r/'hes/scripts/report116.inc').read_text().strip()
    assert t.count(report)==1 and t.count('gBS->FreePages (Held116, 16)')==2
    report2=report.replace('EfiReservedMemoryType, 16,','EfiReservedMemoryType, mPoolSize >> 12,')
    t=t.replace(report,'''for (UINTN AttemptPool=0; AttemptPool<2; ++AttemptPool) {
        mPoolSize = AttemptPool ? HES116_SIZE : 0x80000ULL;
        Bytes = Capacity;
        Scan = gBS->GetMemoryMap (&Bytes, Map, &TempKey, &Step, &TempVersion);
        if (EFI_ERROR (Scan) || Bytes>Capacity) { Status=EFI_LOAD_ERROR; goto Fail; }
        '''+report2+'''
        if (Held116) break;
      }''').replace('gBS->FreePages (Held116, 16)','gBS->FreePages (Held116, mPoolSize >> 12)')
    t=t.replace('I < 16384; ++I) {\n      Words118','I < (mPoolSize >> 2); ++I) {\n      Words118')
    assert 'I < (mPoolSize >> 2)' in t
    t=t.replace('DarwinFlush (Held116, HES116_SIZE);','DarwinFlush (Held116, mPoolSize);')
    t=t.replace(' hestag118=2147483647 heshold117=2048',' hestag118=2147483647 heswide=1 heshold117=2048')
    t=t.replace('" hestag118=%u", Tag118);','" hestag118=%u heswide=%u", Tag118, (UINT32)(mPoolSize == 0x80000ULL));')
    assert 'heswide=%u' in t and 'EfiReservedMemoryType, mPoolSize >> 12,' in t
    boot.write_text(t)
