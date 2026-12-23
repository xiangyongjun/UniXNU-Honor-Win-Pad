#pragma once
#include <stdint.h>
namespace hesufs {
// SMMUv2 ID2. S1 input is UBS, S1 output is IAS. Keep OAS separate.
struct Geometry {
    uint32_t id2, cba2r, tcr, tcr2;
    static unsigned width(unsigned nibble){
        constexpr unsigned sizes[]={32,36,40,42,44,48};
        return nibble<6?sizes[nibble]:0;
    }
    uint32_t summary() const {
        unsigned va=width((id2>>8)&15),ipa=width(id2&15),pa=width((id2>>4)&15);
        if(!(id2&0x1000) || !va || !ipa || !pa)return 0;
        return (va<<16)|(ipa<<8)|pa;
    }
    bool same(const Geometry &g)const{
        return id2==g.id2 && cba2r==g.cba2r && tcr==g.tcr && tcr2==g.tcr2;
    }
};
}
