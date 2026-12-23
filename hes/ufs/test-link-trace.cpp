#include "link_trace.h"
#include <cassert>
#include <cstdio>
using T=hesufs::LinkTrace;
static constexpr T::Sample old{0x10f,0x400,0,0xdead,true};
static constexpr T::Sample clean{0x10f,0,0,0,true};
static T issued(uint16_t attr=0x1561) {
    T t;
    assert(t.observe(old)==T::waitingClear);
    assert(t.observe(clean)==T::armed);
    assert(t.submitted(attr,true)==T::pending);
    return t;
}
int main(){
    T t;
    assert(t.observe(old)==T::waitingClear && t.expire()==T::stale);
    assert(!t.report().submitted && !t.report().value);
    t={};t.observe(old);assert(t.submitted(0x1561,true)==T::invalid);
    t={};assert(t.observe({7,0x400,0,0,true})==T::waitingReady);
    assert(t.expire()==T::notReady);
    t={};t.observe(clean);assert(t.submitted(1,false)==T::lostOwner);
    t=issued();assert(t.observe({0,0x400,0,1,false})==T::lostOwner);
    assert(t.observe(old)==T::lostOwner && !t.report().value);
    t=issued();assert(t.observe(clean)==T::pending && t.expire()==T::timedOut);
    assert(t.observe(old)==T::timedOut && !t.report().value);
    t=issued();assert(t.submitted(1,true)==T::invalid);
    t={};t.observe(clean);assert(t.observe(old)==T::waitingClear);
    for(unsigned i=0;i<32;++i) {
        t=issued();
        auto state=t.observe({15,0x400u|(1u<<i),0,1,true});
        assert(state==((0x71884u&(1u<<i))?T::controllerError:T::complete));
    }
    constexpr uint16_t attrs[]={0x1561,0x1586,0x1587,0x156a,0x1520,0x1540,0x15a9,0x15a0};
    for(auto a:attrs)for(unsigned i=0;i<256;++i){
        t=issued(a);
        assert(t.observe({7,0,0,0,true})==T::pending);
        assert(t.observe({15,0x400,0x100|i,0,true})==(i?T::resultError:T::complete));
        assert(t.report().attribute==a && t.report().result==(0x100|i));
        assert(t.report().initialIS==0x400 && t.report().submitted);
    }
    t=issued();assert(t.observe(old)==T::complete && t.report().value==0xdead);
    puts("UIC trace: stale baseline, ordering, ownership, timeout, 32 IS bits and 2048 results OK");
}
