#pragma once
#include "routes.h"
namespace hesufs {
// Active routes are a lower bound on reservations. This never grants an ASID.
struct Occupancy179 {
    Inventory inv{};
    uint32_t banks[3]{}, counts=0, failure=0, samples=0;
    template<class Read> bool sample(Read read){
        if(failure)return false;
        auto r=inv.inspect(read,!samples);
        ++samples;
        if(r.errors)failure|=1;
        if(r.changed)failure|=2;
        if(r.usbMatches)failure|=4;
        if(r.ufsMatches!=1 || r.ufsRoute || r.bankZero!=1)failure|=8;
        if(read(0x80c)!=0x40 || read(0xc0c)!=0x20003)failure|=16;
        if(r.errors)return false;
        if(samples==1){
            counts=r.valid;
            for(unsigned i=0;i<116;i++){
                if(!(inv.match[i]>>31))continue;
                auto v=inv.route[i],type=(v>>16)&3,bank=v&255;
                if(type==0 && bank<81)banks[bank/32]|=1u<<(bank%32);
                counts+=1u<<(8*(1+type));
            }
            if(banks[0]&8)failure|=32;
        }
        return !failure;
    }
};
}
