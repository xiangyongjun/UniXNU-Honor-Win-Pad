"""Exercise the patched handler and event queue with mock sysctl I/O."""
import subprocess,tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[2]
bsd=root/'upstream/out/hes/macos-27.3-26C5035r/hes_macos/tree/.cache/xnu-work/bsd'
source=(bsd/'dev/arm/systemcalls.c').read_text()
start=source.index('struct hes_events {')
queue=source[start:source.index('extern void hes_early_line',start)]
source=(bsd/'kern/kern_sysctl.c').read_text()
start=source.index('static uint64_t osvariant_status =')
handler=source[start:source.index('SYSCTL_PROC(_kern, OID_AUTO, osvariant_status',start)]
mock=r'''
#include <stdbool.h>
#include <assert.h>
#include <stdint.h>
#include <errno.h>
#include <string.h>
#define STATIC static
#define proc_getpid(p) ((p)->pid)
#define reset_debug_syscall_rejection_mode() ((void)0)
struct proc { int pid; const char *p_comm; };
struct sysctl_oid {int dummy;};
struct sysctl_req {struct proc *p; uint64_t *newptr,*oldptr; size_t oldidx; int err;};
static int sysctl_handle_quad(struct sysctl_oid *o,void *arg,int n,struct sysctl_req *r){
    if(r->err)return r->err;
    if(r->oldptr)*r->oldptr=*(uint64_t *)arg;
    if(r->newptr)*(uint64_t *)arg=*r->newptr;
    return 0;
}
'''
main=r'''
#define call() sysctl_osvariant_status(NULL,&osvariant_status,8,&r)
int main(void){
    struct proc launch={1,"launchd"},daemon={96,"usermanagerd"},other={4,"usermanagerdX"};
    for(unsigned bits=0;bits<4;bits++){
        memset(hes_persona_snapshot,0,sizeof(hes_persona_snapshot));
        osvariant_status=0;
        uint64_t val=0xffffffffffff3fffULL|((uint64_t)bits<<14),out=0;
        struct sysctl_req r={&daemon,&val,NULL,0,0};
        assert(call()==EPERM && !hes_persona_snapshot[0] && !osvariant_status);
        r.p=&launch;
        assert(!call() && hes_persona_snapshot[0]==256+bits && osvariant_status==val);
        assert(call()==EPERM);
        r.newptr=NULL;r.p=&daemon;r.oldidx=8;
        assert(!call() && !hes_persona_snapshot[2]);
        r.oldptr=&out;r.err=EFAULT;
        assert(call()==EFAULT && !hes_persona_snapshot[2]);
        r.err=0;r.p=&other;
        assert(!call() && !hes_persona_snapshot[2]);
        r.p=&daemon;r.oldidx=4;
        assert(!call() && !hes_persona_snapshot[2]);
        r.oldidx=8;
        assert(!call() && !call() && hes_persona_snapshot[2]==2);
        assert(hes_persona_snapshot[1]==256+bits && out==val && osvariant_status==val);
    }
    hes_gate=1;
    hes_record("EXEC 96 usermanagerd");
    hes_record("EXEC 97 usermanagerdX");
    hes_record("EXIT 96 usermanagerd status=0 sig=6 ns=2 code=6");
    hes_record("EXIT 97 usermanagerd status=0 sig=60 ns=2 code=6");
    hes_record("REASON 96 usermanagerd failed assertion: _gPersonaManager != nil");
    assert(hes_drops==5 && hes_persona_snapshot[3]==1 && hes_persona_snapshot[4]==1 && hes_persona_snapshot[5]==1);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/'test'
    subprocess.run(['xcrun','clang','-fsanitize=address,undefined','-fno-sanitize-recover=all','-x','c','-','-o',exe],
                   input=mock+queue+handler+main,text=True,check=True)
    subprocess.run([exe],check=True)
print('Persona cache modes, access checks, failed reads, unchanged values and queue contention OK')
