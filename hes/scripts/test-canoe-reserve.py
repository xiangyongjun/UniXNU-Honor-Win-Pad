"""Compile the generated UEFI selector for both reservation sizes."""
from pathlib import Path
import tempfile,subprocess
here=Path(__file__).resolve().parent
source=(here.parents[1]/'private/silicium/Platforms/Honor/hesPkg/DarwinBoot/DarwinBoot.c').read_text()
prefix=(here/'test-map115.py').read_text().split("code = r'''")[1].split('int main(void)')[0]
a=source.index('STATIC UINT64 mPoolSize')
b=source.index('  return Pick;\n}',a)+len('  return Pick;\n}')
code=prefix+'''
#define EfiReservedMemoryType 0
#define EfiConventionalMemory 7
#define EFI_MEMORY_RUNTIME (1ULL<<63)
#define HES_RANGE_MIN 0xbd220000ULL
'''+source[a:b]+'''
int main(){
 EFI_MEMORY_DESCRIPTOR m[2]={0};
 UINT64 q=0xc2383000,w=0x8c0000000;
 #define run(p) HesRange116(m,sizeof m,sizeof *m,w,0x100000000,q,p)
 m[1].PhysicalStart=0xc0100000;m[1].NumberOfPages=1;
 for (unsigned i=0;i<2;i++){
    mPoolSize=i?65536:524288;
    UINT64 pages=mPoolSize>>12;
    m[0].Type=7;m[0].PhysicalStart=0xbf580000;m[0].NumberOfPages=pages;
    UINT64 p=run(0);
    assert(p==0xbf580000 && !run(p));
    m[0].Type=0;
    assert(run(p)==p);
    --m[0].NumberOfPages;assert(!run(p));++m[0].NumberOfPages;
    q=p+mPoolSize-1024;assert(!run(p));q=0xc2383000;
    m[1].PhysicalStart=p+mPoolSize-4096;assert(!run(p));m[1].PhysicalStart=0xc0100000;
    m[0].Attribute=EFI_MEMORY_RUNTIME;assert(!run(p));m[0].Attribute=0;
 }
}
'''
with tempfile.TemporaryDirectory() as d:
    subprocess.run(['clang','-std=c11','-I',str(here),'-fsanitize=address,undefined','-x','c','-','-o',d+'/test'],input=code,text=True,check=True)
    subprocess.run([d+'/test'],check=True)
assert source.count('FreePages (Held116, mPoolSize >> 12)')==2
assert 'Held116 + HES116_SIZE - 64' in source
print('512/64 KiB UEFI selection, overlap, truncation and exit record OK')
