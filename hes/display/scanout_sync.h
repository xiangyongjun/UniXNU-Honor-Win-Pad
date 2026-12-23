#pragma once
// HES copies the compositor surface to a linear GOP. Snapshot both queues
// once so unrelated later submissions cannot extend this frame's wait.
extern "C" bool native_adreno_both_rings_fences(uint32_t *,uint32_t *,uint32_t *,uint32_t *);
// Zero means no pending snapshot. If progress disappears during a wait,
// keep the last known targets just as on expiry of the time budget.
extern "C" uint64_t hes_wait_scanout(void){
    uint32_t target0=0,target1=0,done0=0,done1=0;
    bool known=native_adreno_both_rings_fences(&target0,&done0,&target1,&done1);
    if(!known)target0=target1=0; // CPU-only or before the first GPU submission
    // Allow one slow startup fence without increasing steady-state latency.
    static unsigned calls;
    const unsigned frame=__atomic_add_fetch(&calls,1u,__ATOMIC_RELAXED);
    const unsigned budget=frame==1?64:8;
    unsigned tries=0;
    const auto ready=[&](){
        return (!target0 || int32_t(done0-target0)>=0) &&
               (!target1 || int32_t(done1-target1)>=0);
    };
    if(known && !ready()){
        const uint64_t start=mach_absolute_time();
        // No GPU lock is held during these sleeps.
        while(tries<budget){
            uint64_t ns=0;
            absolutetime_to_nanoseconds(mach_absolute_time()-start,&ns);
            if(ns>=budget*1000000ULL)break;
            IOSleep(1);
            ++tries;
            uint32_t ignored0,ignored1;
            known=native_adreno_both_rings_fences(&ignored0,&done0,&ignored1,&done1);
            if(!known || ready())break;
        }
    }
    const unsigned state=!known?0:!ready()?3:tries?2:1;
    static unsigned reported;
    if(!(__atomic_fetch_or(&reported,1u<<state,__ATOMIC_RELAXED)&(1u<<state)) ||
       (frame>=2 && frame<=256 && !(frame&(frame-1)))){
        const char *result=state==0?"unknown":state==1?"ready":state==2?"waited":"timeout";
        char line[96];
        snprintf(line,sizeof(line),"MARK GOP %s n=%u target=%x/%x done=%x/%x frame=%u",
                 result,tries,target0,target1,done0,done1,frame);
        hes_record(line);
    }
    return state==1 || state==2 ? 0 : uint64_t(target0)|(uint64_t(target1)<<32);
}

// On a deferred vblank only poll once. The first attempt already used
// the sleep budget and the display work loop also services other clients.
extern "C" bool hes_retry_writer(uint32_t a,uint32_t b,bool pollOnly=false){
    if(!a && !b)return true;
    const uint64_t start=mach_absolute_time();
    for(unsigned n=0;n<=24;++n){
        uint32_t x=0,y=0,i=0,j=0;
        if(!native_adreno_both_rings_fences(&i,&x,&j,&y))return false;
        const bool ready=(!a || int32_t(x-a)>=0) && (!b || int32_t(y-b)>=0);
        if(pollOnly)return ready;
        uint64_t ns=0;
        absolutetime_to_nanoseconds(mach_absolute_time()-start,&ns);
        if(ready || n==24 || ns>=24000000ULL){
            static unsigned reported;
            if(!(__atomic_fetch_or(&reported,ready?1u:2u,__ATOMIC_RELAXED)&(ready?1u:2u))){
                char line[96];
                snprintf(line,sizeof line,"MARK WRITER %s n=%u target=%x/%x done=%x/%x",
                         ready?"ready":"timeout",n,a,b,x,y);
                hes_record(line);
            }
            return ready;
        }
        IOSleep(1);
    }
    return false;
}
