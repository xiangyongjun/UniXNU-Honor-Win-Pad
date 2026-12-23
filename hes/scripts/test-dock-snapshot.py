from pathlib import Path
import subprocess,tempfile
f=next(Path('upstream/out/hes').glob('macos-*/hes_macos/tree/.cache/xnu-work/bsd/dev/arm/systemcalls.c'))
s=f.read_text()
a=s.index('if (!strcmp(child_name, "Dock"))')
b=s.index('if (!strcmp(child_name, "WindowServer"))',a)
test='''
#include <assert.h>
#include <errno.h>
#include <string.h>
enum {SYS_open=5,SYS_openat=463,SYS_open_nocancel=398,SYS_openat_nocancel=464};
unsigned hes_dock_snapshot[7];
void record(const char *child_name,int pid,int code,int error){
''' +s[a:b]+'''
}
int main(void){
    unsigned *v=hes_dock_snapshot;
    record("Finder",2,5,0);
    assert(v[2]==0);
    record("Dock",37,SYS_open,0);
    record("Dock",37,SYS_openat,ENOENT);
    record("Dock",37,SYS_open,EAGAIN);
    record("Dock",37,SYS_open,EACCES);
    record("Dock",38,SYS_openat_nocancel,0);
    assert(v[0]==38 && v[1]==2 && v[2]==5 && v[3]==464 && v[4]==2 && v[5]==1 && v[6]==((5<<16)|EACCES));
}
'''
with tempfile.TemporaryDirectory() as d:
    exe=Path(d)/'dock'
    subprocess.run(['xcrun','clang','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-x','c','-','-o',exe],input=test,text=True,check=True)
    subprocess.run([exe],check=True)
print('Applied XNU Dock counters, process filter and errors OK')
