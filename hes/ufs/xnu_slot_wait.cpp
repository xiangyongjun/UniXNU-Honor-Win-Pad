#include "xnu_slot_wait.h"
#include <kern/clock.h>
#include <mach/mach_time.h>
#include <kern/thread.h>
namespace hesufs {
static SlotIds ids{};
static XnuSlotWait &binding(void *c){return *static_cast<XnuSlotWait *>(c);}
SlotScheduler XnuSlotWait::scheduler(){
    if(!lock || !owner || !drain)return {};
    return {this,
        [](void *){return ids.next();},
        [](void *,unsigned ms){
            uint64_t deadline=0;
            clock_interval_to_deadline(ms,1000000,&deadline);
            return deadline;
        },
        [](void *){return mach_absolute_time();},
        [](void *c,void *event,uint64_t end){
            return IOLockSleepDeadline(binding(c).lock,event,end,THREAD_UNINT)==THREAD_AWAKENED;
        },
        [](void *c,void *event){IOLockWakeup(binding(c).lock,event,true);},
        [](void *c,uint64_t id,uint64_t end){
            auto &b=binding(c);
            return b.drain(b.owner,id,end);
        }};
}
}

namespace hesufs {
enum : unsigned { workerNew, workerReady, workerQueued, workerRunning, workerDone, workerCancelled };
bool XnuSlotWorker::prepare(IOLock *l,void *o,void (*fn)(void *)){
    if(!l || !o || !fn || call || phase!=workerNew)return false;
    lock=l;
    owner=o;
    service=fn;
    call=thread_call_allocate(work,this);
    if(!call)return false;
    __atomic_store_n(&phase,workerReady,__ATOMIC_RELEASE);
    return true;
}
void XnuSlotWorker::scheduleSlot(void *arg){
    auto &w=*static_cast<XnuSlotWorker *>(arg);
    unsigned expected=workerReady;
    if(__atomic_compare_exchange_n(&w.phase,&expected,workerQueued,false,
                                   __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))
        (void)thread_call_enter(w.call);
}
void XnuSlotWorker::work(thread_call_param_t arg,thread_call_param_t){
    auto &w=*static_cast<XnuSlotWorker *>(arg);
    IOLockLock(w.lock);
    unsigned expected=workerQueued;
    if(__atomic_compare_exchange_n(&w.phase,&expected,workerRunning,false,
                                   __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)){
        w.service(w.owner);
        expected=workerRunning;
        __atomic_compare_exchange_n(&w.phase,&expected,workerDone,false,
                                    __ATOMIC_RELEASE,__ATOMIC_RELAXED);
    }
    IOLockUnlock(w.lock);
}
void XnuSlotWorker::cancelLocked(){
    __atomic_store_n(&phase,workerCancelled,__ATOMIC_RELEASE);
}
bool XnuSlotWorker::finishedLocked()const{
    return __atomic_load_n(&phase,__ATOMIC_ACQUIRE)==workerDone;
}
}
