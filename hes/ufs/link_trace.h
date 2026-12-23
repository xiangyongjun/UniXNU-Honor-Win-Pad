#pragma once
#include <stdint.h>

namespace hesufs {
// Passive decoder. One instance per serialized UIC transaction. The caller
// supplies ordered observations and marks the end of a bounded wait.
class LinkTrace {
public:
    enum State : uint8_t {
        empty, waitingReady, waitingClear, armed, pending, complete,
        notReady, stale, timedOut, controllerError, resultError, lostOwner, invalid
    };
    struct Sample {
        uint32_t hcs, interrupt, result, data;
        bool owned;
    };
    struct Report {
        State state;
        uint16_t attribute, selector;
        uint32_t initialIS, lastIS, lastHCS, result, value;
        bool submitted;
    };
private:
    Report r{};
    static constexpr uint32_t done=0x400, errors=0x71804|0x80;
    bool active() const {return r.state<complete;}
public:
    const Report &report() const {return r;}
    // A failed read is not evidence that a lane has left Hibern8.
    enum class TxEvidence { unknown, hibern8, other };
    TxEvidence txEvidence() const {
        if(r.state!=complete || r.attribute!=0x41 || r.selector!=0) return TxEvidence::unknown;
        return r.value==1 ? TxEvidence::hibern8 : TxEvidence::other;
    }
    State observe(Sample s) {
        if(!active()) return r.state;
        if(!s.owned) return r.state=lostOwner;
        if(r.state==empty) r.initialIS=s.interrupt;
        r.lastIS=s.interrupt;
        r.lastHCS=s.hcs;
        if(s.interrupt&errors) return r.state=controllerError;
        if(r.state==pending) {
            if(!(s.interrupt&done)) return pending;
            r.result=s.result;
            if(s.result&255) return r.state=resultError;
            r.value=s.data;
            return r.state=complete;
        }
        if(!(s.hcs&8)) return r.state=waitingReady;
        return r.state=(s.interrupt&done)?waitingClear:armed;
    }
    // Call only upon observing a DME_GET submission, after a clean baseline.
    State submitted(uint16_t attr,bool owned,uint16_t selector=0) {
        if(!active()) return r.state;
        if(!owned) return r.state=lostOwner;
        if(r.state!=armed || !attr) return r.state=invalid;
        r.attribute=attr;
        r.selector=selector;
        r.submitted=true;
        return r.state=pending;
    }
    State expire() {
        if(!active()) return r.state;
        switch(r.state) {
        case waitingReady: return r.state=notReady;
        case waitingClear: return r.state=stale;
        case pending: return r.state=timedOut;
        default: return r.state=invalid;
        }
    }
};
}
