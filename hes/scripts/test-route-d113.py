"""Replay the linked platform's actual GR0 detach loop on synthetic registers."""
from pathlib import Path
import subprocess
from uuid import UUID

u = Path('private/silicium')
board = u / 'Platforms/Honor/hesPkg'
qcom = u / 'Silicon/Qualcomm'
lib = qcom / 'QcomPkg/Library/ArmSmmuDetachLib'
sec = (board / 'Sec112/Sec.c').read_text()
darwin = (board / 'DarwinBoot/DarwinBoot.c').read_text()
capture = sec[sec.index('STATIC VOID\nHesSecCapture'):sec.index('#ifndef MDEPKG_NDEBUG')]
assert 'Write' not in capture and 'gBS' not in capture
assert sec.count('PlatformInitialize ();') == 1
assert (sec.index('HesSecCapture (&Samples.Pre') < sec.index('PlatformInitialize ();')
        < sec.index('HesSecCapture (&Samples.Post') < sec.index('Status = InitializeMemory ();')
        < sec.index('BuildGuidDataHob') < sec.index('LoadDxeCoreFromFv'))
assert darwin.index('D113 %a') < darwin.index('D111 ENTRY') < darwin.index('D110 FW')
assert darwin.index('HesEarly ();') < darwin.index('gBS->LocateProtocol (&gUniXNULoaderProtocolGuid')
out = u / 'Build/hesPkg/DEBUG_CLANGPDB'
guid = UUID('de341137-0e30-4f36-b84e-58971593db31').bytes_le
assert guid in (out / 'FV/SILICIUM_UEFI.fd').read_bytes()[:1048576]
efi = (out / 'AARCH64/hesPkg/DarwinBoot/DarwinBoot/OUTPUT/DarwinBoot.efi').read_bytes()
assert guid in efi and b'D113 %a S' in efi and b'D113 RAW' in efi
linked = (out / 'AARCH64/hesPkg/Sec112/Sec/OUTPUT/Sec.inf').read_text()
assert 'hesPkg/PlatformSec113' in linked
observed139='hesPkg/Detach139' in linked
if observed139:
    lib=board/'Detach139'
else:
    assert 'QcomPkg/Library/ArmSmmuDetachLib' in linked
platform = (board / 'PlatformSec113/PlatformSec.c').read_text()
detach = (lib / 'ArmSmmuDetachLib.c').read_text()
header = (lib / 'SmmuV2.h').read_text()
prefix = Path('hes/scripts/test-route-d110.c').read_text().split('static void delay')[0]
test = prefix + '''
#define STATIC static
#define VOID void
#define IN
#define UINT8 uint8_t
#define UINT16 uint16_t
#define BOOLEAN int
#define FALSE 0
#define TRUE 1
#define ARRAY_SIZE(a) (sizeof(a)/sizeof((a)[0]))
typedef struct {uint32_t a; uint16_t b,c; uint8_t d[8];} EFI_GUID;
#include "hes-sec-d112.h"
_Static_assert(sizeof(HES_SEC_PAIR)==64, "HOB size");
static struct {unsigned NumContextBanks;} SmmuDevice={81};
static unsigned writes;
#define ArmSmmuGr0Read(dev, off) MmioRead32(0x15000000+(off))
#define ArmSmmuGr0Write(dev, off, v) do {assert((off)<4096);regs[(off)/4]=(v);writes++;}while(0)
#define ArmInvalidateTlb() ((void)0)
static unsigned freed[81];
#define ArmSmmuFreeContextBank(i) (freed[i]++)
#define ArmSmmuDetach ArmSmmuDetachAll
''' + header[header.index('#define ARM_SMMU_GR0_ID0'):header.index('// ID Register Fields')] + capture
test += detach[detach.index('BOOLEAN\nArmSmmuSkipStream'):detach.index('VOID\nArmSmmuDetach (')]
test += platform[platform.index('VOID\nPlatformInitialize'):] + '''
int main(void) {
  HES_SEC_PAIR t;
  regs[8]=0x4c017e74;regs[9]=0x60000051;regs[0]=0x002d0406;
  regs[513]=0x80000800;regs[769]=5;
  regs[512]=0x80000060;
  regs[514]=0x80000070;regs[770]=7;
  // HES live.dtb DWC3 SID 0x40, distinct synthetic bank.
  regs[515]=0x80000040;regs[771]=9;
  HesSecCapture(&t.Pre,UINT32_MAX);
  assert(HesKeepUfs() && t.Pre.State==8 && !writes);
  PlatformInitialize();
  HesSecCapture(&t.Post,t.Pre.Watch);
  assert(t.Post.State==8 && t.Post.RawSmr==0x80000060 && !t.Post.RawS2cr);
  assert(writes==4 && regs[514]==0x70 && regs[770]==0x20007);
  assert(regs[515]==0x40 && regs[771]==0x20009 && freed[9]==1);
  assert(!freed[0] && !freed[5] && freed[7] && regs[513]==0x80000800);
  regs[627]=0x80000060;assert(!HesKeepUfs());
  regs[512]=0;assert(!HesKeepUfs());
  regs[627]=0;regs[512]=0x80010061;assert(!HesKeepUfs());
  regs[512]=0x80000060;regs[768]=1;assert(!HesKeepUfs());
  regs[768]=0x10000;assert(!HesKeepUfs());
  regs[768]=0;regs[18]=1;assert(!HesKeepUfs());
  PlatformInitialize();
  assert(regs[512]==0x60 && regs[768]==0x20000 && freed[0]==1 && !freed[5]);
  regs[18]=0;assert(!HesKeepUfs());
  regs[18]=1;reads=0;
  HesSecCapture(&t.Pre,UINT32_MAX);
  assert(t.Pre.State==1 && t.Pre.Watch==UINT32_MAX && reads==4);
  regs[18]=0;regs[512]=UINT32_MAX;
  HesSecCapture(&t.Pre,UINT32_MAX);
  assert(t.Pre.State==3 && t.Pre.Watch==UINT32_MAX);
}
'''
if observed139:
    assert 'gHesRelease139 |= 1U << i' in test
    test=test.replace('  assert(writes==4', '  assert(gHesRelease139==8);\n  assert(writes==4')
    test=test.replace('  assert(regs[512]==0x60', '  assert(gHesRelease139==9);\n  assert(regs[512]==0x60')
exe = 'private/d113-work/test-sec'
subprocess.run(['clang','-std=c11','-Ihes/scripts','-fsanitize=address,undefined',
                '-x','c','-','-o',exe], input=test, text=True, check=True)
subprocess.run([exe], check=True)
print('D113 SEC and DarwinBoot GUID, platform detach replay, PRE/POST capture OK')
