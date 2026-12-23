"""Exercise the two real completion wait paths with a controlled clock and IRQ."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess
here=Path(__file__).resolve().parent
source=(here.parent/'display/canoe_io.inc').read_text()
q=source[source.index('    void waitQueue('):source.index('    static void notify(')]
single=source[source.index('    void wait(unsigned attempt'):source.index('    bool disarm(')]
code=r'''
#include "canoe_latency.h"
#include <cassert>
#include <cstdio>
struct Lock {bool held=false;};
constexpr int THREAD_UNINT=0;
unsigned spin=0,slept=0;
bool interrupt=false;
void IODelay(unsigned us){spin+=us;}
void clock_interval_to_deadline(unsigned n,unsigned scale,uint64_t *p){assert(scale==1000);*p=n;}
void IOLockLock(Lock *p){assert(!p->held);p->held=true;}
void IOLockUnlock(Lock *p){assert(p->held);p->held=false;}
void IOLockSleepDeadline(Lock *p,unsigned *key,uint64_t end,int){
    assert(p->held);
    slept+=unsigned(end);
    if(interrupt)++*key;
}
struct Mock{
    struct Engine {unsigned op(unsigned q){return q*256;} unsigned event=1;}engine;
    struct Disk {unsigned shorts=0;void wait(){slept+=1000;}}diskIO;
    Lock lock,*signal=&lock;
    unsigned queueTimeouts[2]{},queueIrqs[2]{},irqs=0,observed=0,misses=0,tail=0;
    bool queueSleeping[2]{};
    bool interrupts=true;
    hesufs::CanoeLatency latency;
    unsigned rd(unsigned off){return off==0x20?1:tail;}
''' + q + single + r'''
};
int main(){
    Mock s;
    for(unsigned i=0;i<32;i++)s.waitQueue(1,0,i,true);
    assert(!slept && spin==116);
    s.waitQueue(1,0,32,true);
    assert(slept==44 && !s.latency.stats[s.latency.irqSleeps]);
    s.tail=32;
    s.waitQueue(1,0,4,false);
    assert(slept==44 && !s.lock.held);
    s.tail=0;
    interrupt=true;
    s.waitQueue(1,0,4,false);
    assert(slept==88 && s.queueIrqs[1]==1 && !s.queueSleeping[1]);
    s.wait(4,false);
    assert(slept==132 && s.observed==1);
    interrupt=false;
    s.wait(4,false);
    assert(!s.misses && slept==176);
    s.wait(64,false);
    assert(s.misses==1 && slept==1176);
    s.signal=nullptr;
    s.wait(32,true);
    assert(spin==160 && !s.lock.held);
    puts("CQ wait: no 1 ms stall on fast path, pending tail, IRQ, deadline and fallback OK");
}
'''
with TemporaryDirectory() as tmp:
    subprocess.run(['xcrun','clang++','-std=c++17','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',
                    '-I',str(here),'-x','c++','-','-o',tmp+'/t'],input=code,text=True,check=True)
    subprocess.run([tmp+'/t'],check=True)
