from pathlib import Path
import subprocess
code = r'''
#include <stdint.h>
#include <assert.h>
#include <string.h>
#define STATIC static
#define CONST const
#define VOID void
#define UINT8 uint8_t
#define UINT32 uint32_t
#define UINT64 uint64_t
#define UINTN uintptr_t
#define MAX_UINT64 UINT64_MAX
#define CopyMem memcpy
typedef struct {UINT32 Type, pad; UINT64 PhysicalStart, VirtualStart, NumberOfPages, Attribute;} EFI_MEMORY_DESCRIPTOR;
#include "map115.inc"
int main(void) {
 struct {EFI_MEMORY_DESCRIPTOR d; UINT64 ext;} m[2]={0};
 EFI_MEMORY_DESCRIPTOR out={0};
 UINT64 q=0xc2384000;
 m[0].d.PhysicalStart=0xb8000000;m[0].d.NumberOfPages=0xbdd0;m[0].d.Type=7;
 m[1].d.PhysicalStart=0x8c0000000;m[1].d.NumberOfPages=0x10000;
 #define check(x) HesMap115(m,sizeof m,sizeof m[0],x,&out)
 assert(check(q)==8 && out.Type==7);
 assert(check(0xc238c000)==8 && check(0xc237f000)==8);
 assert(check(0xc3dd0000)==4 && check(0xc3dcfc00)==8);
 assert(check(0x8c0000000)==8 && out.PhysicalStart==0x8c0000000);
 assert(check(0)==1 && check(q+1)==1 && check(UINT64_MAX-1023)==1);
 assert(HesMap115(m,sizeof m-1,sizeof m[0],q,&out)==1);
 assert(HesMap115(m,sizeof m,0,q,&out)==1);
 m[1]=m[0];assert(check(q)==3);
 m[1].d.NumberOfPages=UINT64_MAX;assert(check(q)==2);
 m[1].d.NumberOfPages=0;assert(check(q)==2);
}
'''
exe='private/d115-work/test-map'
subprocess.run(['clang','-std=c11','-fsanitize=address,undefined','-Ihes/scripts','-x','c','-','-o',exe],input=code,text=True,check=True)
subprocess.run([exe],check=True)
efi=Path('private/silicium/Build/hesPkg/DEBUG_CLANGPDB/AARCH64/hesPkg/DarwinBoot/DarwinBoot/OUTPUT/DarwinBoot.efi').read_bytes()
assert b'D115 MAP S%u' in efi and b'D115 TYPE' in efi
print('D115 synthetic memory descriptors, bounds and firmware labels OK')
