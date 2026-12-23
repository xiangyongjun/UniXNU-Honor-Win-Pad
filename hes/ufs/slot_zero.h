#pragma once
#include "bootstrap_nop.h"
namespace hesufs {
// SDB only. All entry points require the same owner/IRQ lock. The binding
// supplies an absolute bounded wait and a unique nonzero request identity.
class SlotZero {
    NopWindow window{};
    bool used=false;
    template<class IO> static bool ready(IO &io,const Memory &m) {
        if(!io.exclusive() || !io.noOutstanding() || !io.linkAndPrivateIrqReady() ||
           !io.validMappings(m))return false;
        const auto tr=m.pool[Transfer].iova,tm=m.pool[Task].iova;
        auto status=io.read(0x30);
        return tr && tm && tr!=tm && (status==15 || status==0x10f) &&
            io.read(0x34)==1 && !io.read(0x300) &&
            io.read(0x50)==uint32_t(tr) && io.read(0x54)==tr>>32 &&
            io.read(0x70)==uint32_t(tm) && io.read(0x74)==tm>>32 &&
            io.read(0x60)==1 && io.read(0x80)==1 && !io.read(0x58) && !io.read(0x78) &&
            (io.read(0x24)&1) && !io.read(0x20) && io.exclusive();
    }
public:
    // Pass the latched IS before acknowledgement and the live doorbell.
    // Only the registered interrupt source may deliver this event.
    bool interrupt(uint64_t id,uint32_t is,uint32_t doorbell){
        if(is!=1 || doorbell){window.timeout();return false;}
        return window.irq(id,1);
    }
    bool callback(uint64_t id){return window.callback(id);}
    bool returned(uint64_t id){return window.finish(id);}
    void expire(){window.timeout();}
    template<class IO> NopEvents exchange(IO &io,const Memory &m){
        const NopEvents held{0,0,0,false,false,true};
        if(used)return held;
        used=true;
        if(!ready(io,m))return held;
        const auto id=io.slotCookie();
        if(!window.arm(id))return held;
        io.slotFence();
        if(!ready(io,m) || !window.submit(id)){window.timeout();return held;}
        io.write(0x58,1);
        // The binding sleeps with the lock dropped and returns locked after
        // draining the interrupt handler. A failed drain always vetoes success.
        if(!io.waitAndDrainSlot(id,5000)){window.timeout();return held;}
        auto events=window.close();
        if(events.busy || !ready(io,m))return held;
        io.slotFence();
        return events;
    }
};
}
