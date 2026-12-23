#pragma once
#include <stdint.h>
namespace hesufs {
// One counter per loaded driver. Never wrap a request identifier to zero.
class SlotIds {
    uint64_t last;
public:
    constexpr explicit SlotIds(uint64_t initial=0):last(initial){}
    SlotIds(const SlotIds &)=delete;
    SlotIds &operator=(const SlotIds &)=delete;
    uint64_t next(){
        uint64_t old=__atomic_load_n(&last,__ATOMIC_RELAXED);
        while(old!=UINT64_MAX){
            if(__atomic_compare_exchange_n(&last,&old,old+1,false,
                                           __ATOMIC_RELAXED,__ATOMIC_RELAXED))return old+1;
        }
        return 0;
    }
};
// Thread context only, including deferred completion. All calls are under
// one sleepable owner lock. The hard interrupt must never take this lock.
struct SlotScheduler {
    void *context;
    uint64_t (*nextId)(void *);
    uint64_t (*deadline)(void *,unsigned);
    uint64_t (*now)(void *);
    bool (*sleepLocked)(void *,void *,uint64_t);
    void (*wakeLocked)(void *,void *);
    bool (*drainLocked)(void *,uint64_t,uint64_t);
};
class SlotWait {
    SlotScheduler ops{};
    uint64_t id=0;
    enum Phase { fresh, waiting, finished, failed, closed } phase=fresh;
public:
    bool bind(SlotScheduler s){
        if(ops.context || !s.context || !s.nextId || !s.deadline || !s.now ||
           !s.sleepLocked || !s.wakeLocked || !s.drainLocked)return false;
        ops=s;
        return true;
    }
    uint64_t arm(){
        if(!ops.context || phase!=fresh)return 0;
        id=ops.nextId(ops.context);
        phase=id?waiting:failed;
        return id;
    }
    void signal(uint64_t token,bool ok){
        if(phase!=waiting)return;
        phase=(ok && token==id)?finished:failed;
        ops.wakeLocked(ops.context,this);
    }
    bool wait(uint64_t token,unsigned ms){
        if(!id || token!=id || !ms || (phase!=waiting && phase!=finished)){
            phase=failed;
            return false;
        }
        auto *c=ops.context;
        const auto end=ops.deadline(c,ms);
        while(phase==waiting){
            if(ops.now(c)>=end || !ops.sleepLocked(c,this,end)){
                phase=failed;
                return false;
            }
        }
        if(phase!=finished || ops.now(c)>=end || !ops.drainLocked(c,id,end) ||
           phase!=finished || ops.now(c)>=end){
            phase=failed;
            return false;
        }
        phase=closed;
        return true;
    }
};
}
