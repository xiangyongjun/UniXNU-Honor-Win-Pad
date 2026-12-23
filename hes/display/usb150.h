#pragma once
#include "usb149.h"
#include "../ufs/routes.h"

struct Usb150 {
    Usb149 base;
    unsigned state=0,flags=0,gctl=~0u,dctl=~0u,usb2=~0u,pipe=~0u;
    unsigned ep=~0u,status=~0u,route=~0u;
    template<class Map,class Sync,class Delay,class Mark>
    void probe(Map map,Sync sync,Delay delay,Mark mark){
        const volatile uint32_t *d=nullptr,*gcc=nullptr,*aux=nullptr;
        base.probe([&](unsigned pa){
            auto p=map(pa);
            if(pa==0xa60c000)d=p;
            if(pa==0x139000)gcc=p;
            if(pa==0x150000)aux=p;
            return p;
        },sync,delay,[&](){state=base.state;mark();});
        state=base.state;
        if(state!=21)return;
        state=0x20;
        if(base.id!=0x33313130||base.hw!=0x4020400a||!d||!gcc||!aux)return;
        const volatile uint32_t *s=map(0x15000000);
        if(!s){state=0x21;return;}
        hesufs::Inventory inventory{};
        auto reg=[&](unsigned off){return s[off/4];};
        auto first=inventory.inspect(reg,true);
        if(first.errors){state=0x22;flags=first.errors;return;}
        auto ready=[&](){
            sync();
            return gcc[1]==0xfa22f800&&aux[6]==0xfa222800&&gcc[6]==0x08000001&&
                gcc[36]==0x08000001&&gcc[37]==0x08000001&&
                (gcc[10]&0x80000001u)==1&&(gcc[11]&0x80000001u)==1&&d[72]==base.id;
        };
        state=0x23;mark();
        if(!ready())return;
        gctl=d[0x110/4];dctl=d[0x704/4];status=d[0x70c/4];ep=d[0x720/4];
        usb2=d[0x200/4];pipe=d[0x2c0/4];sync();
        if(gctl==~0u||dctl==~0u||status==~0u||ep==~0u||usb2==~0u||pipe==~0u){
            state=0x24;return;
        }
        delay(2);
        if(!ready()){state=0x25;return;}
        if(gctl!=d[0x110/4]||dctl!=d[0x704/4]||ep!=d[0x720/4]||
           usb2!=d[0x200/4]||pipe!=d[0x2c0/4]||((status^d[0x70c/4])&(1u<<22))){
            state=0x26;return;
        }
        sync();
        auto second=inventory.inspect(reg,false);
        if(second.errors||second.changed){state=0x27;flags=(second.changed<<16)|second.errors;return;}
        route=second.usbMatches?second.usbRoute:~0u;
        flags=(second.usbMatches<<16)|((gctl>>12)&3);
        if(gctl&(1u<<11))flags|=4;
        if(dctl&(1u<<30))flags|=8;
        if(dctl&(1u<<31))flags|=16;
        if(status&(1u<<22))flags|=32;
        if(ep)flags|=64;
        if(second.distinct(0))flags|=128;
        state=0x28;
    }
};
