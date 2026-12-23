#pragma once
#include "slot_irq.h"
namespace hesufs {
// Prior to registration, even transient activity belongs to another user.
template<class Read> bool idle297(Read read){
    constexpr unsigned word=4*(SlotIrq::intid/32);
    constexpr unsigned bit=1u<<(SlotIrq::intid%32);
    for(unsigned i=0;i<2;++i){
        if(!(read(0x80+word)&bit) || (read(0x100+word)&bit) ||
           (read(0x200+word)&bit) || (read(0x300+word)&bit))return false;
    }
    return true;
}
// Single-shot SPI. ArmCpu masks the source before enqueueing. Keep the
// registration pinned even on success. No clearing or re-enabling here.
template<class Read,class Clock,class Current>
bool drain297(uint64_t deadline,Read read,Clock now,Current current){
    constexpr unsigned word=4*(SlotIrq::intid/32);
    constexpr unsigned bit=1u<<(SlotIrq::intid%32);
    unsigned quiet=0;
    for(unsigned n=0;n<4096;++n){
        if(now()>=deadline || !current())return false;
        // Require group 1 readback so a page of inaccessible zeros fails.
        if(!(read(0x80+word)&bit))return false;
        unsigned state=read(0x100+word);
        state|=read(0x200+word);
        state|=read(0x300+word);
        if(state&bit){quiet=0;continue;}
        if(++quiet==2)return current() && now()<deadline;
    }
    return false;
}
}
