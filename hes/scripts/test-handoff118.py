from pathlib import Path
import subprocess
u=Path('private/silicium')
s=(u/'Platforms/Honor/hesPkg/DarwinBoot/DarwinBoot.c').read_text()
start=s.index('  if (Check116 == 8 && Held116 != 0)')
end=s.index('  DEBUG ((DEBUG_ERROR, "D116 HOLD',start)
assert s.index('Check116 = 8') < start < end < s.index('if (Held116 && HesRange116')
efi=(u/'Build/hesPkg/DEBUG_CLANGPDB/AARCH64/hesPkg/DarwinBoot/DarwinBoot/OUTPUT/DarwinBoot.efi').read_bytes()
assert b' heshold117=%u' in efi
assert b' hestag118=%u' in efi
wide='heswide=%u' in s[start:end]
size='mPoolSize' if wide else 'HES116_SIZE'
assert s[start:end].count(f'DarwinFlush (Held116, {size})')==1
snippet=s[start:end].replace('    __asm__ volatile ("mrs %0, cntvct_el0" : "=r" (Ticks118));','    Ticks118=0xffffffff;').replace('(volatile UINT32 *)(UINTN)Held116','data')
code=r'''
#include <cassert>
#include <cstdio>
#include <cstring>
#include "check118.h"
using UINT64=uint64_t;
static uint32_t data[16384];
#define HES116_SIZE 65536
static void DarwinFlush(uint64_t,unsigned n){assert(n==sizeof(data));}
using UINT32=uint32_t;
using UINTN=size_t;
#define AsciiStrLen strlen
#define AsciiStrStr strstr
#define AsciiSPrint snprintf
#define EFI_BAD_BUFFER_SIZE 1
struct Boot {char CommandLine[1024];};
int append(Boot *Args,unsigned Check116,uint64_t Held116){
 int Status=0;
''' + snippet + r'''
 return 0;
Fail: return Status;
}
int main(){
 Boot a={"-v"};
 assert(!append(&a,3,0)&&!strcmp(a.CommandLine,"-v"));
 for(unsigned i=0;i<2048;i++){
    Boot b={"-v"};
    unsigned addr=0xb8000000u+i*65536,slot=0,base=0;
    assert(!append(&b,8,addr));
    unsigned tag=0,bad=0;
    assert(sscanf(b.CommandLine,"-v hestag118=%u heshold117=%u",&tag,&slot)==2);
    assert(tag==0x7fffffff);
    assert(hesCheck118(data,addr,tag,bad)==8&&!bad);
    assert(hesDecode117(true,slot,base)==8&&base==addr);
    assert(append(&b,8,addr));
 }
 memset(a.CommandLine,'x',1023);
 assert(append(&a,8,0xb8000000));
}
'''
if 'Diag125' in snippet:
    assert b' hesdiag125=%u' in efi
    code=code.replace('int Status=0;', 'int Status=0; UINT32 Diag125=0x51080700;').replace('&&!strcmp(a.CommandLine,"-v")','&&!strcmp(a.CommandLine,"-v hesdiag125='+str(0x51080703)+'")')
    code=code.replace('assert(tag==0x7fffffff);','assert(strstr(b.CommandLine," hesdiag125='+str(0x51080708)+'"));assert(tag==0x7fffffff);')
import tempfile
with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/'handoff'
    for size in ([65536,524288] if wide else [65536]):
        test=code
        if wide:
            assert b'heswide=%u' in efi
            test=test.replace('static uint32_t data[16384];', f'constexpr unsigned mPoolSize={size}; static uint32_t data[mPoolSize/4];')
            test=test.replace('hestag118=%u heshold117=',f'hestag118=%u heswide={int(size>65536)} heshold117=')
            test=test.replace('assert(tag==0x7fffffff);','assert(tag==0x7fffffff); for(unsigned j=16384;j<mPoolSize/4;++j) assert(data[j]==((j&1?tag:addr)^(0x9e3779b9u*j)));')
        subprocess.run(['xcrun','clang++','-std=c++17','-O2','-fsanitize=address,undefined','-Ihes/display','-x','c++','-','-o',exe],input=test,text=True,check=True)
        subprocess.run([exe],check=True)
        print('D118 marker and firmware argument round-trip OK',size)
