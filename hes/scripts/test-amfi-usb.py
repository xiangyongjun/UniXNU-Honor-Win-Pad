"""Exercise the linked source's panic formatter and the host's D9 reassembly."""
import json, runpy, subprocess, tempfile, zlib
from pathlib import Path
import watch190
root=Path(__file__).resolve().parents[2]
src=next((root/'upstream/out/hes').glob('*/*/tree/.cache/xnu-work/osfmk/kern/debug.c')).read_text()
a=src.index('const bool hesAmfiCopy =')
b=src.index('hes_panic_rows(first_message);',a)
fragment=src[a:b]
code=r'''
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
typedef uintptr_t vm_offset_t;
typedef char command_t[17];
struct proc {char name[17];};
struct proc fixture={"ExampleDriver"};
static int have;
char *proc_name_address(void *p){return ((struct proc *)p)->name;}
static bool panic_get_thread_proc_task(void *t,void *task,struct proc **out){*out=have?&fixture:NULL;return have;}
#define current_thread() NULL
#define ml_nofault_copy(a,b,n) memcpy((void *)(b),(void *)(a),(n))
const char *hes_copy_label(void){return "D58 CD 112233445566 PROC EVT 00 OBJ 00 OK 0";}
static void format(const char *message,unsigned hes_abort_state){
 char hes_first_message[391]={0},first_message[391]={0};
 unsigned hes_message_ready=0;
 const char *hes_abort_detail="prior abort";
 snprintf(first_message,sizeof(first_message),"%s",message);
''' + fragment + r'''
 assert(hes_message_ready==1);
 puts(hes_first_message);
}
int main(void){
 have=1;
 format("\"AMFI: failed to create OSDictionary copy: 14\\n\" @OSEntitlements.cpp:863",2);
 have=0;
 format("AMFI: failed to create OSDictionary copy: 14",0);
 format("other panic",2);
 format("other panic",0);
}
'''
with tempfile.TemporaryDirectory() as t:
    exe=Path(t)/'test'
    subprocess.run(['clang','-x','c','-Wall','-Werror','-fsanitize=address,undefined','-o',exe,'-'],input=code,text=True,check=True)
    lines=subprocess.check_output([exe],text=True).splitlines()
assert len(lines)==4 and 'AMFI-COPY proc=ExampleDriver D58 CD 112233445566 PROC ' in lines[0]
assert 'AMFI-COPY proc=UNKNOWN' in lines[1] and 'prior abort' not in lines[0]
assert lines[2:]==['other panic | prior abort','other panic']
summarize=runpy.run_path(str(Path(__file__).with_name('boot-events.py')))['summarize']
packets=[]
data=lines[0].encode().ljust(17*24,b'\x00')
for i in range(17):
    part=(i+5)%17
    raw=('HES243-DB000243%08X%08X%08X'%(i,11,part)+data[part*24:(part+1)*24].hex().upper()+'-').encode()
    packets.append(watch190.decode_d9(raw+b'%08X'%zlib.crc32(raw)))
events=list(summarize([json.dumps(dict(entry=2,ep0=packets))]))
assert events==['2 PANIC '+lines[0]]
timeline=runpy.run_path(str(Path(__file__).with_name('login-display-report.py')))['timeline']
out='\n'.join(timeline(events))
assert '返回 14，进程 ExampleDriver，路径 PROC' in out and '112233445566' not in out
out='\n'.join(timeline(['3 PANIC '+lines[0].split(' | ')[0]]))
assert '返回 14' in out and 'ExampleDriver' not in out
print('AMFI panic USB context, missing process, earlier abort and 17-part reassembly OK')
