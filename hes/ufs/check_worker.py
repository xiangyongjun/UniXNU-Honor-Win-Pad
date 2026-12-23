"""Run the production deferred callback with deterministic host substitutes."""
from pathlib import Path
import subprocess,tempfile
src=Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as tmp:
    tmp=Path(tmp)
    for header in ('IOKit/IOLocks.h','kern/thread_call.h','kern/clock.h','mach/mach_time.h','kern/thread.h'):
        p=tmp/header
        p.parent.mkdir(exist_ok=True)
        p.touch()
    code=r'''
#include <cassert>
#include <stdint.h>
using IOLock=bool;
using thread_call_param_t=void *;
using thread_call_t=void *;
static void (*job)(void*,void*);
static void *target;
static int entries;
static bool held;
static void IOLockLock(bool *l){assert(!*l);*l=true;}
static void IOLockUnlock(bool *l){assert(*l);*l=false;}
static thread_call_t thread_call_allocate(decltype(job) f,void *w){job=f;target=w;return w;}
static bool thread_call_enter(void *w){assert(w==target);++entries;return false;}
static void clock_interval_to_deadline(unsigned,unsigned,uint64_t *v){*v=10;}
static uint64_t mach_absolute_time(){return 1;}
enum {THREAD_UNINT,THREAD_AWAKENED};
static int IOLockSleepDeadline(bool*,void*,uint64_t,int){return 1;}
static void IOLockWakeup(bool*,void*,bool){}
#include "xnu_slot_wait.cpp"
#include "xnu_nop.h"
struct Board {
    void *worker=nullptr;
    void (*enqueue)(void*)=nullptr;
    bool complete() const {return worker && enqueue;}
};
struct Device {
    unsigned mode,expired=0;
    uint64_t takeSlotInterrupt(){assert(held);return mode==1?0:77;}
    bool slotCallback(uint64_t id){assert(held && id==77);return mode!=2;}
    bool slotReturned(uint64_t id){assert(held && id==77);return mode!=3;}
    void slotTimeout(){++expired;}
    bool verifyNop(int &,Board b,hesufs::SlotScheduler s,void *,bool (*)(void*),uint64_t){
        assert(held);
        b.enqueue(b.worker);
        IOLockUnlock(&held);
        if(mode!=4)job(target,nullptr);
        IOLockLock(&held);
        if(mode==7)return true;
        return s.drainLocked(s.context,mode==5?78:77,10);
    }
};
int main(){
    for(unsigned mode=0;mode<8;++mode){
        hesufs::XnuNop<Device> binding;
        Device device{mode};
        int host=0;
        held=true;
        auto run=[&](){return binding.runLocked(device,host,Board{},&held,&device,
            +[](void*){return true;},1,&device,[](void *ctx,uint64_t id,uint64_t end){
                assert(held && id==77 && end==10);
                return static_cast<Device*>(ctx)->mode!=6;
            });};
        assert(run()==(mode==0));
        assert(!run());
        held=false;
        job(target,nullptr);
        assert(device.expired==unsigned(mode>=1 && mode<=3));
    }
    for(int n=0;n<4;n++){
        int calls=0;
        entries=0;
        hesufs::XnuSlotWorker w;
        auto service=[](void *p){assert(held);++*static_cast<int*>(p);};
        assert(w.prepare(&held,&calls,service));
        assert(!w.prepare(&held,&calls,service));
        if(n==1)w.cancelLocked();
        w.scheduleSlot(&w);
        w.scheduleSlot(&w);
        assert(entries==(n==1?0:1));
        if(n==2)w.cancelLocked();
        if(entries)job(target,nullptr);
        if(n==3)job(target,nullptr);
        assert(!held && calls==(n==0 || n==3));
        assert(w.finishedLocked()==bool(calls));
    }
}
'''
    exe=tmp/'worker'
    subprocess.run(['clang++','-std=c++17','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',
                    '-I',str(tmp),'-I',str(src),'-x','c++','-','-o',exe],input=code,text=True,check=True)
    subprocess.run([exe],check=True)
    print('Worker normal, cancelled, pending cancellation and duplicate cases OK')
