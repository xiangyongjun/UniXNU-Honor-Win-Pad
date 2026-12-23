#pragma once
#include <stdint.h>
// Match the SM8850P GCC branch layout in iceland/package/usb/IcelandDwc3.cpp.
// This probe does not turn clocks on, reset hardware or start DMA.
struct Usb147 {
    unsigned state=0,missing=0,power=~0u,phy=~0u,master=~0u;
    unsigned id=~0u,hw=~0u,dsts=~0u;
    template<class Map,class Sync> void probe(Map map,Sync sync){
        auto gcc=map(0x139000);
        auto aux=map(0x150000);
        if(!gcc||!aux){state=1;return;}
        constexpr unsigned offsets[]={0x90,0x94,0x18,0x28,0x2c,0x68,0x6c,0x70};
        auto sample=[&](){
            power=gcc[1];phy=aux[6];missing=0;
            if(power==~0u||(power&0x80000001u)!=0x80000000u)missing|=1;
            if(phy==~0u||(phy&0x80000001u)!=0x80000000u)missing|=2;
            for(unsigned i=0;i<8;i++){
                unsigned v=gcc[offsets[i]/4];
                if(i==2)master=v;
                if((v&0x80000001u)!=1)missing|=4u<<i;
            }
            sync();
            return missing==0;
        };
        if(!sample()){state=2;return;}
        auto regs=map(0xa60c000);
        if(!regs){state=3;return;}
        if(!sample()){state=4;return;}
        id=regs[0x120/4];sync();
        unsigned hi=id>>16;
        if(hi!=0x5533&&hi!=0x3331&&hi!=0x3332){state=5;return;}
        if(!sample()||regs[0x120/4]!=id){state=6;return;}
        hw=regs[0x140/4];dsts=regs[0x70c/4];sync();
        state=(hw==~0u||dsts==~0u)?7:8;
    }
};
