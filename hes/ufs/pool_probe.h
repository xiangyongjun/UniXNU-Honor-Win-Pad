#pragma once
#include "wired.h"
namespace hesufs {
// CPU-only rehearsal. No bus addresses, domain or queue publication.
struct PoolProbe {
    unsigned status=0, pages=0, high=0, gaps=0, lowPn=0, highPn=0;
    template<class Kernel,class Managed>
    void run(unsigned cap, Managed managed){
        *this={};
        if(!(cap&0x01000000u)){status=2;return;}
        Wired<Kernel> w;
        uint8_t *pool[Count]{};
        uint64_t pa[32]{};
        unsigned held=0;
        for(unsigned i=0;i<Count && !status;++i){
            auto p=w.pin(rounded(i));
            if(!p){status=0x10+i;break;}
            pool[held++]=p;
            for(size_t j=0;j<rounded(i);j+=4096){
                uint64_t a=0;
                if(pages>=32 || !w.physical(p+j,a)){status=0x20+i;break;}
                unsigned pn=unsigned(a>>12);
                if(!managed(pn)){status=0x30+i;break;}
                for(unsigned k=0;k<pages;++k)if(pa[k]==a)status=0x40+i;
                if(status)break;
                if(!pages || pn<lowPn)lowPn=pn;
                if(pn>highPn)highPn=pn;
                if(a>>32)++high;
                if(j && a!=pa[pages-1]+4096)++gaps;
                pa[pages++]=a;
            }
        }
        unsigned k=0;
        for(unsigned i=0;i<held && !status;++i)
            for(size_t j=0;j<rounded(i);j+=4096){
                uint64_t a=0;
                if(!w.physical(pool[i]+j,a) || a!=pa[k++]){status=0x50+i;break;}
            }
        while(held){--held;w.unpin(pool[held],rounded(held));}
        if(!w.empty())status=0x60;
        if(!status)status=1;
    }
};
}
