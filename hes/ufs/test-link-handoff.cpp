#include "link_handoff.h"
#include <cassert>
#include <cstdio>
using namespace hesufs;
using H=LinkHandoff;
static uint64_t epoch=7;
static bool held(uintptr_t id,uint64_t gen){return id==9 && gen==epoch;}
int main(){
    H::Capture a{};
    a.hci={0x400,0xd5c7031f,0x10f,0,1,0,1,0,0,0,0,0x400};
    a.routes.valid=a.routes.ufsMatches=a.routes.bankZero=1;
    a.transfer=0xc2385000;a.task=0xc2386000;
    a.cbarType=1;a.sctlr=0xa9f00e0;a.fsr=0x400;
    H::Owner o{9,7,held};
    a.controller=9;a.generation=7;a.sequence=1;
    auto second=a;second.sequence=2;
    H duplicate;
    assert(duplicate.begin(a,a,o)==H::changed);
    H stale;
    assert(stale.begin(a,second,{9,8,held})==H::unowned);
    H denied;
    assert(denied.begin(a,second,{})==H::unowned);
    denied.submitted(0x1561);
    assert(!denied.report().submitted);
    for(int i=0;i<12;i++){
        H h;auto b=second;
        switch(i){
        case 0:b.hci.tdb=1;break;
        case 1:b.hci.is=0x1400;break;
        case 2:b.routes.changed=1;break;
        case 3:b.routes.bankZero=2;break;
        case 4:b.fsr|=2;break;
        case 5:b.sctlr|=1;break;
        case 6:b.task=a.transfer;break;
        case 7:b.transfer=1ULL<<36;break;
        case 8:b.task+=4096;break;
        case 9:b.hci.is=0;break;
        case 10:b.generation++;break;
        case 11:b.controller++;break;
        }
        constexpr H::Status expected[]={H::signature,H::route,H::context,H::queues,H::changed,H::changed};
        assert(h.begin(a,b,o)==expected[i/2]);
        assert(h.begin(a,second,o)==expected[i/2]);
    }
    for(unsigned loss=0;loss<=4;loss++){
        epoch=7;
        H h;
        assert(h.begin(a,second,o)==H::tracking && h.report().state==LinkTrace::waitingClear);
        if(loss==0)epoch++;
        h.observe(15,0,0,0);
        if(loss==1)epoch++;
        h.submitted(0x1561);
        if(loss==2)epoch++;
        if(loss==3){epoch++;h.expire();}
        h.observe(15,0x400,0,42);
        if(loss==4)assert(h.report().state==LinkTrace::complete && h.report().value==42);
        else assert(h.status()==H::revoked && h.report().state==LinkTrace::lostOwner);
    }
    for(unsigned selector=0;selector<2;++selector) {
        H h;
        assert(h.begin(a,second,o)==H::tracking);
        h.observe(15,0,0,0);
        h.submitted(0x41,selector);
        assert(h.txEvidence()==LinkTrace::TxEvidence::unknown);
        h.observe(15,0x400,0,1);
        assert(h.txEvidence()==(selector?LinkTrace::TxEvidence::unknown:LinkTrace::TxEvidence::hibern8));
    }
    for(unsigned value=1;value<=2;++value){
        epoch=7;
        H h;
        assert(h.begin(a,second,o)==H::tracking);
        h.observe(15,0,0,0);
        h.submitted(0x41);
        h.observe(15,0x400,0,value);
        assert(h.txEvidence()!=LinkTrace::TxEvidence::unknown);
        ++epoch;
        assert(h.txEvidence()==LinkTrace::TxEvidence::unknown);
        assert(h.status()==H::revoked);
        assert(h.report().state==LinkTrace::complete && h.report().value==value);
        --epoch;
        assert(h.txEvidence()==LinkTrace::TxEvidence::unknown);
    }
    puts("UFS passive handoff and owner loss tests OK");
}
