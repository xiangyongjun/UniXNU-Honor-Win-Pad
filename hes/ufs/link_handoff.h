#pragma once
#include "snapshot.h"
#include "routes.h"
#include "link_trace.h"

namespace hesufs {
// Passive, inherited CB0 only. Not a DMA grant. Samples and owner witness
// must come from the same serialized capture, never from different boots.
class LinkHandoff {
public:
    enum Status { missing, signature, route, context, queues, changed, unowned, tracking, revoked };
    struct Capture {
        uintptr_t controller;
        uint64_t generation, sequence;
        Snapshot hci;
        Routes routes;
        uint64_t transfer, task;
        uint32_t cbarType, sctlr, fsr;
    };
    struct Owner {
        uintptr_t controller;
        uint64_t generation;
        bool (*held)(uintptr_t,uint64_t);
    };
private:
    Owner owner{};
    Status status_=missing;
    LinkTrace trace{};
    bool current() const {
        return owner.controller && owner.generation && owner.held &&
               owner.held(owner.controller,owner.generation);
    }
    static Status check(const Capture &c) {
        // A previous UIC completion is optional. No other IS bits expected.
        if((c.hci.mismatch()&0x7ff) || (c.hci.is&~0x400u))return signature;
        const Routes &r=c.routes;
        if(!r.valid || r.errors || r.changed || r.ufsMatches!=1 || r.ufsRoute || r.bankZero!=1)
            return route;
        if(c.cbarType!=1 || c.sctlr!=0x0a9f00e0 || c.fsr!=0x400)return context;
        if(!c.transfer || !c.task || c.transfer==c.task ||
           ((c.transfer|c.task)&1023) || ((c.transfer|c.task)>>36))return queues;
        return tracking;
    }
    bool valid() {
        if(status_!=tracking)return false;
        if(current())return true;
        status_=revoked;
        trace.observe({0,0,0,0,false});
        return false;
    }
public:
    static Status inspectPassive(const Capture &c) {
        const auto s=check(c);
        return s==tracking ? unowned : s;
    }
    Status begin(const Capture &a,const Capture &b,Owner witness) {
        if(status_!=missing)return status_;
        status_=check(a);
        if(status_!=tracking)return status_;
        status_=check(b);
        if(status_!=tracking)return status_;
        if(!a.sequence || b.sequence<=a.sequence || a.controller!=b.controller ||
           a.generation!=b.generation || a.transfer!=b.transfer || a.task!=b.task || a.hci.is!=b.hci.is)
            return status_=changed;
        owner=witness;
        if(owner.controller!=a.controller || owner.generation!=a.generation || !current())
            return status_=unowned;
        trace.observe({b.hci.hcs,b.hci.is,0,0,true});
        return status_;
    }
    Status status() const {return status_;}
    const LinkTrace::Report &report() const {return trace.report();}
    void observe(uint32_t hcs,uint32_t is,uint32_t result,uint32_t data) {
        if(valid())trace.observe({hcs,is,result,data,true});
    }
    // Keep completed samples available for diagnostics, but never report
    // them as current evidence after the observed owner has changed.
    LinkTrace::TxEvidence txEvidence() {
        return valid() ? trace.txEvidence() : LinkTrace::TxEvidence::unknown;
    }
    void submitted(uint16_t attr,uint16_t selector=0) {
        if(valid())trace.submitted(attr,true,selector);
    }
    void expire() {if(valid())trace.expire();}
};
}
