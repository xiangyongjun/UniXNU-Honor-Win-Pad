#pragma once
#include <stdint.h>

namespace hesusb {
// One boot, one native reset. Publish the time origin before accepting
// observer reads. A second call permanently invalidates the time series.
struct ResetTime243 {
    static constexpr unsigned tag=0xbb000000u;
    // A six-bit sample with bit 5 set and a zero time code is reserved.
    static constexpr unsigned multiple=tag|32u, badClock=tag|(32u<<6),
                              unavailable=tag|(32u<<6)|32u;
    static constexpr unsigned pending=1;
    unsigned word=0,frequency=0;
    uint64_t returned=0;

    bool begin(){
        unsigned empty=0;
        if(__atomic_compare_exchange_n(&word,&empty,pending,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))
            return true;
        __atomic_store_n(&word,multiple,__ATOMIC_RELEASE);
        return false;
    }
    static unsigned ms(uint64_t ticks,unsigned hz){
        // Clamp before multiplying, even if the counter has jumped.
        if(ticks>=uint64_t(hz)*5)return 4095;
        uint64_t n=ticks*1000/hz;
        return n<4095?unsigned(n):4095;
    }
    // Only the winner of begin() may write these immutable fields.
    void finish(uint64_t start,uint64_t end,unsigned hz){
        unsigned value=badClock;
        if(hz && end>=start){
            frequency=hz;
            returned=end;
            value=tag|(ms(end-start,hz)<<12);
        }
        unsigned old=pending;
        __atomic_compare_exchange_n(&word,&old,value,false,__ATOMIC_RELEASE,__ATOMIC_RELAXED);
    }
    unsigned photo() const {
        unsigned v=__atomic_load_n(&word,__ATOMIC_ACQUIRE);
        return v<=pending?unavailable:v;
    }
    // Take the ticket BEFORE reading DCTL. A return racing that read cannot
    // retrospectively qualify the sample. No additional MMIO or waiting.
    unsigned ticket() const {
        unsigned v=photo();
        return v==unavailable || v==multiple || v==badClock ? 0:v;
    }
    void sample(unsigned prior,unsigned i,uint64_t now,unsigned ctl){
        if(!prior || (i!=2 && i!=3) || ctl==~0u || now<returned)return;
        unsigned shift=i==2?6:0;
        if((prior>>shift)&63)return;
        unsigned t=ms(now-returned,frequency)/100;
        unsigned code=(t>=30?31:t+1)|((ctl>>25)&32);
        __atomic_compare_exchange_n(&word,&prior,prior|(code<<shift),false,
                                    __ATOMIC_RELEASE,__ATOMIC_RELAXED);
    }
};
}
