#pragma once
#include "usb148.h"
// HES-W00. Only GCC writes, no controller reset, endpoint or DMA setup.
struct Usb149 {
    Usb148 power;
    unsigned state=0,halted=0,changed=0,id=~0u,hw=~0u,dsts=~0u;
    template<class Map,class Sync,class Delay,class Mark>
    void probe(Map map,Sync sync,Delay delay,Mark mark){
        auto g=map(0x139000);
        auto a=map(0x150000);
        power.probe([&](unsigned pa){return pa==0x139000?g:a;},sync,delay);
        state=power.state;
        if(state!=8)return;
        constexpr unsigned offsets[]={0x28,0x2c,0x68,0x6c,0x70};
        auto ready=[&](){
            sync();
            return g[1]==0xfa22f800u && a[6]==0xfa222800u &&
                   g[6]==0x08000001u && g[36]==0x08000001u && g[37]==0x08000001u;
        };
        if(!ready()){state=9;return;}
        unsigned original[5];
        for(unsigned i=0;i<5;i++){
            original[i]=g[offsets[i]/4];
            if(original[i]==~0u){state=10;return;}
        }
        for(unsigned i=0;i<5;i++){
            auto reg=g+offsets[i]/4;
            if(!ready()||*reg!=original[i]){state=11;return;}
            if(!(original[i]&1)){
                *reg=original[i]|1u;
                sync();
                changed|=1u<<i;
            }
        }
        delay(1);
        bool pending=false;
        auto check=[&](){
            pending=false;
            if(!ready())return false;
            halted=0;
            for(unsigned i=0;i<5;i++){
                unsigned v=g[offsets[i]/4];
                if(v==~0u||!(v&1))return false;
                if(v>>31)halted|=1u<<i;
            }
            sync();
            // PIPE and PHY branches can be gated until PHY initialization.
            pending=(halted&3)!=0;
            return !pending;
        };
        for(unsigned i=0;!check();i++){
            if(!power.waitForClocks || !pending || i==3){state=12;return;}
            delay(1);
        }
        const volatile uint32_t *d=map(0xa60c000);
        if(!d){state=13;return;}
        state=14;mark();
        if(!check()){state=15;return;}
        id=d[0x120/4];sync();
        unsigned hi=id>>16;
        if(hi!=0x5533&&hi!=0x3331&&hi!=0x3332){state=16;return;}
        if(!check()||d[0x120/4]!=id){state=17;return;}
        state=18;mark();
        if(!check()){state=19;return;}
        hw=d[0x140/4];sync();
        dsts=d[0x70c/4];sync();
        state=(hw==~0u||dsts==~0u)?20:21;
    }
};
