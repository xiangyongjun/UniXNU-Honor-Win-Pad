#pragma once
#define HES_ROUTE_ONLY
#include "../display/smmu108.h"
#undef HES_ROUTE_ONLY

constexpr uint64_t gr0Base=0x15000000;
// Only an identity-mapped Device page is eligible. This is a CPU translation
// check, not a statement about SMMU ownership or DMA.
static inline bool devicePage(uint64_t par, uint64_t page=gr0Base) {
    return !(par&1) && (par&0x000ffffffffff000ULL)==page &&
           ((par>>56)&0xf3)==0;
}

// ID1=60000051: 4 KiB pages, 2^(6+1) global pages, 81 banks.
// Only query the mode of bank 0 after the exact KBL route was reproduced.
constexpr unsigned gr1=4096, cb0=128*4096;
template<class Map, class Read>
static uint64_t bankMode(const HesRoute &s, Map mapped, Read read) {
    constexpr auto refused=0x410c000000000000ULL;
    if(s.id0!=0x4c017e74 || s.id1!=0x60000051 || s.control!=0x002d0406 ||
       s.fault || s.matches!=1 || s.slot || s.smr!=0x80000060 || s.s2cr)
        return refused|1;
    if(!mapped(gr0Base+gr1) || !mapped(gr0Base+cb0))return refused|2;
    const auto attr=read(gr1), mode=read(cb0);
    if(attr==0xffffffff || mode==0xffffffff || read(cb0)!=mode ||
       read(gr1)!=attr || read(0x800)!=s.smr || read(0xc00)!=s.s2cr ||
       read(0)!=s.control || read(0x48))return refused|3;
    return 0x410c880000000000ULL|(uint64_t((attr>>16)&3)<<32)|mode;
}

enum class Report { Summary, Smr, S2cr };
template<Report report=Report::Summary, class Map, class Read, class Test>
static uint64_t compareRoute(Map mapped, Read read, Test test) {
    // OEM warning carries a diagnostic in KBL's synchronous EFI status.
    // 0x4109 | state before, state after, slot | final sCR0.
    // ff = no unique slot, fe = snapshots differ, f = no CPU mapping,
    // e = unexpected HES geometry, d = Block I/O comparison failed.
    constexpr uint64_t tag=0x4109000000000000ULL;
    auto sample=[&](HesRoute &s)->unsigned {
        if(!mapped())return 15;
        if(read(0x20)!=0x4c017e74 || read(0x24)!=0x60000051)return 14;
        return hesRoute(s,read);
    };
    HesRoute a={}, b={};
    unsigned x=sample(a);
    uint64_t result=tag|(uint64_t(x)<<44);
    if(x<4 || x>9)return result|(0xffULL<<32)|a.control;
    if(test()!=0)return result|(0xdffULL<<32)|a.control;
    unsigned y=sample(b);
    bool same=x==y && a.id0==b.id0 && a.id1==b.id1 && a.control==b.control &&
              a.fault==b.fault && a.matches==b.matches && a.slot==b.slot &&
              a.smr==b.smr && a.s2cr==b.s2cr;
    unsigned slot=!same?0xfe:b.matches==1?b.slot:0xff;
    // Only report details for a stable reproduction of the KBL baseline.
    if(same && x==8 && slot==0 && b.control==0x002d0406) {
        if constexpr(report==Report::Smr)return 0x410a880000000000ULL|b.smr;
        if constexpr(report==Report::S2cr)return 0x410b880000000000ULL|b.s2cr;
    }
    return result|(uint64_t(y)<<40)|(uint64_t(slot)<<32)|b.control;
}
