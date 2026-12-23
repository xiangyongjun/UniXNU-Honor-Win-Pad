#pragma once
#include <stdint.h>
namespace hesufs {
// The two HES latency groups both request 44 us. XNU's WFE recommendation
// is a hint, not a hard bound on scheduling or interrupt latency.
struct CanoeLatency {
    static constexpr unsigned voteUs=44;
    uint64_t hint=0;
    unsigned stats[7]{};
    enum { windows, shortChecks, deadlines, backoffs, irqSleeps, missed, active };
    void count(unsigned i){__atomic_add_fetch(stats+i,1u,__ATOMIC_RELAXED);}
    void set(uint64_t &slot,bool on){
        __atomic_store_n(&slot,on?hint:0,__ATOMIC_RELEASE);
        __atomic_store_n(stats+active,on?voteUs:0u,__ATOMIC_RELEASE);
        if(on)count(windows);
    }
    // First check hot CQ entries. Unsignalled queues cannot rely on the
    // main CQ interrupt. Back off only on long stalls, keeping the original
    // 512-iteration fault bound. Each completion restarts the fast path.
    static unsigned delayUs(unsigned attempt,bool irq){
        if(attempt<4)return 1;
        if(!irq && attempt<32)return 4;
        if(attempt<64)return voteUs;
        return 1000;
    }
};
}
