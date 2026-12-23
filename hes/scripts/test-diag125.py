from pathlib import Path
import subprocess
prefix=Path('hes/scripts/test-map115.py').read_text().split("code = r'''")[1].split('int main(void)')[0]
code=prefix+r'''
#define EFI_ERROR(x) (x)
#define HES_FIXED124 0xBD210000ULL
#define HES116_SIZE 65536
#define EFI_MEMORY_RUNTIME (1ULL<<63)
static UINT32 diag(EFI_MEMORY_DESCRIPTOR *Map,UINT32 Result,int Scan){
 UINT32 Diag125=0;
 UINTN Bytes=sizeof(*Map),Capacity=Bytes,Step=Bytes;
 #include "diag125.inc"
 return Diag125;
}
int main(void){
 EFI_MEMORY_DESCRIPTOR d={.PhysicalStart=HES_FIXED124,.NumberOfPages=16,.Type=7};
 assert(diag(&d,8,0)==0x51080700);
 d.Type=4;assert(diag(&d,8,0)==0x51080400);
 d.NumberOfPages=15;assert(diag(&d,8,0)==0x51280400);
 d.Attribute=EFI_MEMORY_RUNTIME;assert(diag(&d,4,0)==0x51780400);
 d.PhysicalStart+=65536;assert(diag(&d,8,0)==0x5104ff00);
 assert(diag(&d,5,1)==0x5145ff00);
}
'''
exe='private/d125-work/test-diag125'
subprocess.run(['clang','-std=c11','-fsanitize=address,undefined','-Ihes/scripts','-x','c','-','-o',exe],input=code,text=True,check=True)
subprocess.run([exe],check=True)
