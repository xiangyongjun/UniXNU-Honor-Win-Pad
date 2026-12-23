#pragma once
#include "bootstrap_nop.h"
namespace hesufs {
// CPU-only transport. Never publish these pages, install a context or ring a doorbell.
class PrivateNop {
    unsigned scenario=0;
    bool encoded=false;
public:
    NopEvents exchangeSlotZero(const Memory &m){
        auto *d=m.pool[Transfer].cpu;
        auto *req=m.pool[Management].cpu;
        const auto addr=m.pool[Management].iova;
        if(get32(d)!=0x11000000 || get32(d+4) || get32(d+8)!=15 || get32(d+12) ||
           get32(d+16)!=uint32_t(addr) || get32(d+20)!=uint32_t(addr>>32) ||
           get32(d+24)!=0x00800400 || get32(d+28)!=0x04800000)return {};
        for(unsigned i=0;i<4608;i++)if(req[i])return {};
        encoded=true;
        if(scenario==2)return {1,0,0,false,false,true};
        put32(d+8,0);
        req[512]=0x20;
        req[515]=scenario==1?1:0;
        return {1,1,1,true,true,false};
    }
    unsigned run(const Memory &m){
        if(!pristineLists(m) || !m.pool[Management].cpu)return 0;
        auto *d=m.pool[Transfer].cpu;
        auto *req=m.pool[Management].cpu;
        unsigned mask=0;
        for(scenario=0;scenario<3;scenario++){
            encoded=false;
            __builtin_memset(req,0xa5,4608);
            const auto c=issueBootstrapNop(*this,m);
            bool ok=scenario==0?c.valid():scenario==1?
                (!c.valid() && c.transaction==0x20 && c.tag==1 && !c.ocs):
                (!c.valid() && c.busy && c.ocs==15 && !c.completed && !c.returnedCount);
            put32(d,0);put32(d+8,0);
            __builtin_memset(req,0,4608);
            if(!encoded || !ok || !pristineLists(m))break;
            mask|=1u<<scenario;
        }
        return mask;
    }
};
}
