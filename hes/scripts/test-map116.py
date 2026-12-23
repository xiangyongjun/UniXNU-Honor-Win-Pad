from pathlib import Path
import subprocess
prefix=Path('hes/scripts/test-map115.py').read_text().split("code = r'''")[1].split('int main(void)')[0]
code=prefix+r'''
#define EfiReservedMemoryType 0
#define EfiConventionalMemory 7
#define EFI_MEMORY_RUNTIME (1ULL<<63)
#include "reserve116.inc"
int main(void){
 struct {EFI_MEMORY_DESCRIPTOR d; UINT64 extra;} m[3]={0};
 EFI_MEMORY_DESCRIPTOR *a=&m[0].d,*b=&m[1].d,*c=&m[2].d;
 a->Type=5;a->PhysicalStart=0xc1c46000;a->NumberOfPages=0xd50;
 b->Type=7;b->PhysicalStart=0xb8001000;b->NumberOfPages=64;
 c->Type=7;c->PhysicalStart=0x8c0000000;c->NumberOfPages=0x10000;
 UINT64 q=0xc2383000,w=0x8c0000000,p=0xb8010000;
 #define run(held) HesRange116(m,sizeof m,sizeof m[0],w,0x100000000,q,held)
 assert(run(0)==p && !run(p));
 b->Type=0;b->PhysicalStart=p;b->NumberOfPages=16;
 assert(run(p)==p && !run(0));
 b->NumberOfPages=15;assert(!run(p));b->NumberOfPages=16;
 b->Attribute=EFI_MEMORY_RUNTIME;assert(!run(p));b->Attribute=0;
 q=p+1024;assert(!run(p));q=0xc2383000;
 w=p-4096;assert(!run(p));w=0x8c0000000;
 c->PhysicalStart=p+4096;assert(!run(p));c->PhysicalStart=0x8c0000000;
 assert(!run(p+4096) && !run(0xc0000000));
 assert(!HesRange116(m,sizeof m-1,sizeof m[0],w,1,q,p));
 c->NumberOfPages=UINT64_MAX;assert(!run(p));
}
'''
exe='private/d116-work/test-map'
subprocess.run(['clang','-std=c11','-fsanitize=address,undefined','-Ihes/scripts','-x','c','-','-o',exe],input=code,text=True,check=True)
subprocess.run([exe],check=True)
u=Path('private/silicium')
src=(u/'Platforms/Honor/hesPkg/DarwinBoot/DarwinBoot.c').read_text()
assert src.index('Check116 = 8') < src.index('D116 HOLD') < src.index('if (Held116 && HesRange116') < src.index('Status = gBS->ExitBootServices')
efi=(u/'Build/hesPkg/DEBUG_CLANGPDB/AARCH64/hesPkg/DarwinBoot/DarwinBoot/OUTPUT/DarwinBoot.efi').read_bytes()
assert b'D116 HOLD' in efi and b'D115 MAP' in efi
print('D116 candidate selection, overlap, reserved range and handoff checks OK')
