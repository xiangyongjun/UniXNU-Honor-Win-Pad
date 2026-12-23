#pragma once
#include "host.h"
namespace hesufs {
// The transport owns interrupt accounting and the bounded wait. These
// observations must belong to this request; never derive them from the UPIU.
struct NopEvents {
    unsigned submitted, completed, returnedCount;
    bool irq, callback, busy;
    Completion decode(unsigned transaction, unsigned tag, unsigned ocs) const {
        return {transaction,tag,ocs,submitted,completed,returnedCount,irq,callback,busy};
    }
};
// Persistent per-controller window. Serialize all updates with the IRQ
// owner lock. A terminal timeout cannot be undone by a late callback.
class NopWindow {
    enum Step { idle, armed, issued, interrupted, called, returned, consumed, expired };
    Step step=idle;
    uint64_t cookie=0;
    bool advance(uint64_t id,Step from,Step to) {
        if(!id || id!=cookie || step!=from) {
            step=expired;
            return false;
        }
        step=to;
        return true;
    }
public:
    bool arm(uint64_t id) {
        if(step!=idle || !id)return false;
        cookie=id;
        step=armed;
        return true;
    }
    bool submit(uint64_t id){return advance(id,armed,issued);}
    bool irq(uint64_t id,unsigned mask) {
        if(mask!=1)step=expired;
        return advance(id,issued,interrupted);
    }
    bool callback(uint64_t id){return advance(id,interrupted,called);}
    bool finish(uint64_t id){return advance(id,called,returned);}
    void timeout(){if(step!=returned)step=expired;}
    NopEvents close() {
        if(step!=returned){step=expired;return {0,0,0,false,false,true};}
        step=consumed;
        return {1,1,1,true,true,false};
    }
};
// Called once by Controller::bootstrapNop with the lease and mappings held.
// Management slot zero has a 512-byte request area and a 4096-byte response.
template<class Transport> Completion issueBootstrapNop(Transport &io,const Memory &m) {
    auto *slot=m.pool[Transfer].cpu;
    auto *req=m.pool[Management].cpu;
    if(!req || !pristineLists(m))return {};
    __builtin_memset(req,0,512+4096); // NOP OUT and task tag are both zero.
    put32(slot,0x11000000); // UFS storage, no data, interrupt requested
    put32(slot+8,15);
    // The transport must publish coherent writes before ringing, and
    // acquire DMA results on completion. Never inspect a pending response.
    const NopEvents events=io.exchangeSlotZero(m);
    const Completion incomplete=events.decode(0,0,15);
    if(events.busy || !events.irq || !events.callback || events.submitted!=1 ||
       events.completed!=1 || events.returnedCount!=1)return incomplete;
    const auto *rsp=req+512;
    if(rsp[1] || rsp[6] || rsp[7] || rsp[8] || rsp[10] || rsp[11])return incomplete;
    return events.decode(rsp[0],rsp[3],get32(slot+8)&0xff);
}
}
