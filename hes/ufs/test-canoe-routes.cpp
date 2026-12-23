#include "canoe_routes.h"
#include <cassert>
#include <cstdio>
using namespace hesufs;
int main(){
    unsigned regs[1024]{},reads=0;
    regs[0]=0x002d0406;regs[8]=0x4c017e74;regs[9]=0x60000051;regs[10]=0x5211;
    regs[512]=0x80000060;regs[514]=0x80020800;regs[770]=2;
    auto get=[&](unsigned a){++reads;assert(!(a&3) && a<4096);return regs[a/4];};
    for(unsigned variant=0;variant<4;variant++){
        unsigned mode=variant&1;
        regs[516]=regs[772]=regs[517]=regs[773]=0;
        regs[515]=mode?0x80000040:0x40;regs[771]=mode?3:0x20003;
        Inventory inv;
        assert(!inv.inspect(get,true).errors);
        assert(inv.canPinGpi());
        if(variant&2){
            regs[516]=Inventory::gpiMatch;regs[772]=4;
            regs[517]=Inventory::qupMatch;regs[773]=4;
            CanoeRoutes unexpected;
            assert(!unexpected.audit(inv,get,mode));
            inv.pinGpi();
            assert(!inv.canPinGpi());
        }
        CanoeRoutes s;
        reads=0;
        assert(s.audit(inv,get,mode) && s.validFor(mode) && !s.validFor(!mode));
        unsigned initial=reads;
        auto faultOnly=[&](unsigned off){assert(off==0x48);return get(off);};
        for(unsigned i=1;i<160;i++)assert(s.audit(inv,faultOnly,mode));
        assert(s.reused && reads==initial+159);
        printf("USB=%u initial=%u total=%u\n",mode,initial,reads);
        s.invalidate();assert(!s.validFor(mode));
        assert(s.audit(inv,get,mode) && reads==initial*2+159);
        regs[18]=1;assert(!s.audit(inv,faultOnly,mode));regs[18]=0;
        s.invalidate();assert(!s.audit(inv,get,mode));
        for(unsigned i=0;i<116;i++){
            CanoeRoutes t;
            assert(t.audit(inv,get,mode));
            t.invalidate();
            regs[512+i]^=0x80000000;
            assert(!t.audit(inv,get,mode) && t.poisoned);
            regs[512+i]^=0x80000000;
            if(inv.match[i]>>31){
                CanoeRoutes u;assert(u.audit(inv,get,mode));
                u.invalidate();
                regs[768+i]^=1;assert(!u.audit(inv,get,mode));regs[768+i]^=1;
            }
        }
    }
}
