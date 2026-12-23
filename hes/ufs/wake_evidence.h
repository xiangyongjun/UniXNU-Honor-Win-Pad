#pragma once
#include <stdint.h>
namespace hesufs {
// One serialized wake attempt. No register access, retries or DMA grant.
class WakeEvidence {
public:
    enum State { idle, pending, awaitingExit, observedExit, stale, skipped,
                 failed, timedOut, ownershipLost, invalid };
private:
    State state_=idle;
    bool active() const {return state_==pending || state_==awaitingExit;}
public:
    State state() const {return state_;}
    State begin(bool owned, bool sent, uint32_t baselineIS) {
        if(state_!=idle)return state_=invalid;
        if(!owned)return state_=ownershipLost;
        if(!sent)return state_=skipped;
        if(baselineIS&(0x400|0x20))return state_=stale;
        if(baselineIS&0x71884)return state_=failed;
        return state_=pending;
    }
    // Supply ordered samples before acknowledging completion bits.
    State sample(bool owned,uint32_t is,uint32_t result,uint32_t hcs) {
        if(!owned)return state_=ownershipLost;
        if(!active())return state_;
        if(is&0x71884)return state_=failed;
        if(state_==pending){
            if(!(is&0x400))return (is&0x20)?state_=invalid:state_;
            if(result&255)return state_=failed;
            state_=awaitingExit;
        }
        if(is&0x20)state_=(hcs&0x700)>0x200?failed:observedExit;
        return state_;
    }
    State expire(){if(active())state_=timedOut;return state_;}
};
}
