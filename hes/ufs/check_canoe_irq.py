"""Run the actual Canoe IRQ sleep, deferred wake and fallback against mock XNU."""
from pathlib import Path
import subprocess, tempfile
src=(Path(__file__).resolve().parents[1]/'display/canoe_io.inc').read_text()
methods=src[src.index('    bool split=false;'):src.index('    static void idle')]
handler='#ifdef HES_UFS_WIDE\n'+src[src.index('void HesItsBus::interrupt'):].rsplit('}',1)[0]
mock=r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#define HES_UFS_WIDE 1
struct HesItsBus{
    static void interrupt(unsigned,unsigned);
    unsigned seen[2]{},enabled=0,events[2]{};
    struct {unsigned translator=0x17050040;} its;
} hesIts;
using thread_call_param_t=void*;
unsigned spiOwner,mode,slept,woken,queued;
void IODelay(unsigned){}
void IOSleep(unsigned){}
void *lastWake;
bool masked=true,locked=false;
constexpr unsigned THREAD_UNINT=0;
int armcpu_spi_mask(unsigned id,bool v){assert(id==297);masked=v;return mode==3;}
void thread_call_enter(int){++queued;}
void clock_interval_to_deadline(unsigned n,unsigned scale,uint64_t *t){
    assert(n==2 && scale==1000000);*t=123;
}
void IOLockLock(int){assert(!locked);locked=true;}
void IOLockUnlock(int){assert(locked);locked=false;}
void IOLockWakeup(int,void *key,bool){lastWake=key;assert(locked);++woken;}
void IOLockSleepDeadline(int,void*,uint64_t,unsigned);
struct CanoeIO {
    unsigned signal=1,wake=1,irqs=0,misses=0,observed=0,irqFailure=0;
    bool interrupts=true,esiReady=false,esiActive=false;
    static void notifyLane(void *,void *);
    int laneWake[2]{2,3};
    bool current(){return true;}
    struct {unsigned event=1<<20;unsigned op(unsigned i){return 256+256*i;}} engine;
    struct {void shortWait(){}void wait(){}} diskIO;
    unsigned regs[256]{};
    void wr(unsigned a,unsigned v){if(a==32 || a==448 || a==704)regs[a/4]&=~v;else regs[a/4]=v;}
    unsigned rd(unsigned a){return regs[a/4];}
    METHODS
} canoeIO;
HANDLER
void IOLockSleepDeadline(int,void*,uint64_t end,unsigned){
    assert(locked && end==123);++slept;
    if(mode==1){
        IOLockUnlock(1);CanoeIO::interrupt(&spiOwner);
        CanoeIO::notify(&canoeIO,nullptr);IOLockLock(1);
    }
}
int main(){
    auto &s=canoeIO;
    assert(s.arm(2) && !masked);
    CanoeIO::interrupt(&spiOwner);s.wait(0);
    assert(!slept && masked && s.irqs==1 && queued==1 && s.disarm(2));
    CanoeIO::notify(&s,nullptr);
    mode=1;assert(s.arm(1));s.wait(0);
    assert(slept==1 && s.irqs==2 && woken==2 && !s.misses && s.disarm(1));
    s.split=true;
    for(unsigned bits:{1u,2u,3u}){
        assert(s.arm(2));
        unsigned prev=woken;
        s.regs[8]=s.engine.event;
        s.regs[448/4]=bits&1;s.regs[704/4]=bits>>1;
        CanoeIO::interrupt(&spiOwner);CanoeIO::notify(&s,nullptr);
        assert(!masked && !s.rd(448) && !s.rd(704) && !s.rd(32));
        assert(woken==prev+unsigned(__builtin_popcount(bits)) && lastWake==&s.queueIrqs[bits>>1]);
        assert(s.disarm(2));
    }
    assert(s.queueIrqs[0]==2 && s.queueIrqs[1]==2);
    s.split=false;
    s.wr(0x300,1);s.wr(0x384,hesIts.its.translator);
    s.split=true;s.esiReady=true;
    unsigned prev=queued;
    for(unsigned q=0;q<2;q++)HesItsBus::interrupt(q,q+4);
    assert(queued==prev && hesIts.seen[0]==16 && hesIts.seen[1]==32);
    assert(s.arm(2) && masked && s.esiActive && s.rd(0x300)==3 && !s.rd(0x24));
    for(unsigned q:{1u,0u}){
        unsigned addr=s.engine.op(q)+192;
        s.regs[addr/4]=1;
        HesItsBus::interrupt(q,q+4);
        assert(hesIts.events[q]==1 && ++prev==queued);
        CanoeIO::notifyLane(&s.queueIrqs[q],nullptr);
        assert(lastWake==&s.queueIrqs[q] && !s.rd(addr));
    }
    assert(s.disarm(2) && masked && !s.esiActive && s.rd(0x300)==1);
    HesItsBus::interrupt(0,4);assert(queued==prev);
    s.misses=3;
    assert(s.arm(2) && s.disarm(2) && !s.esiReady && !s.misses);
    assert(s.arm(2) && !masked && s.disarm(2));
    s.split=false;
    puts("LPI test delivery, separate ESI wakeups, late IRQ and SPI fallback OK");
    mode=2;
    for(unsigned n=0;n<3;n++){
        assert(s.interrupts && s.arm(2));s.wait(0);
        assert(s.disarm(2) && masked && !s.rd(0x24) && !s.rd(452) && !s.rd(708));
    }
    assert(!s.interrupts && s.arm(1) && masked && s.misses==3);
    mode=3;s.interrupts=true;assert(!s.arm(1) && !s.disarm(1));
    puts("Canoe IRQ before/during sleep, deferred wake, missed IRQ fallback and mask failure OK");
}
'''
with tempfile.TemporaryDirectory() as d:
    exe=Path(d)/'irq'
    subprocess.run(['xcrun','clang++','-std=c++17','-Wall','-Wextra','-Werror',
                    '-fsanitize=address,undefined','-x','c++','-','-o',exe],
                   input=mock.replace('METHODS',methods).replace('HANDLER',handler),text=True,check=True)
    subprocess.run([exe],check=True)
