#pragma once
#include <stdint.h>
namespace hesusb {
// Read-only HES snapshot. No regulator, reset or PHY writes.
struct Photo243 {
    static unsigned session(volatile const uint32_t *q,volatile const uint32_t *gcc){
        if(!q || !gcc)return 0;
        unsigned m=q[0x808/4],h=q[0x810/4],c=gcc[11];
        if(m==~0u || h==~0u || c==~0u)return 0;
        return 128|(m&1)|((m&8)>>2)|((m&256)>>6)|(((h>>20)&1)<<3)|
               (((h>>28)&1)<<4)|((c&1)<<5)|((c>>31)<<6);
    }
    static unsigned controller(volatile const uint32_t *d){
        if(!d)return 0;
        unsigned g=d[68],hs=d[128],ss=d[176],cfg=d[448];
        if(g==~0u || hs==~0u || ss==~0u || cfg==~0u)return 0;
        return 0x800u|(cfg&7)|(((g>>11)&7)<<3)|(((hs>>6)&1)<<6)|
            ((hs>>31)<<7)|(((ss>>17)&1)<<8)|((ss>>31)<<9)|((g&1)<<10);
    }
    template<class Sync> static unsigned phy(volatile const uint32_t *p,Sync sync){
        if(!p)return 0;
        unsigned last=0;
        for(unsigned pass=0;pass<2;pass++){
            sync();
            unsigned sleep=p[0x3c/4],por=p[0x50/4],common=p[0x54/4],suspend=p[0x64/4];
            unsigned cfg=p[0x94/4],fsel=p[0xb8/4],pll=p[0x154/4];
            if(sleep==~0u || por==~0u || common==~0u || suspend==~0u ||
               cfg==~0u || fsel==~0u || pll==~0u)return 0;
            unsigned value=(common&0x77)|((sleep&1)<<3)|((por&2)<<6)|
                ((suspend&12)<<6)|((cfg&2)<<9)|((fsel&1)<<11)|((pll&1)<<12);
            if(pass && value!=last)return 1u<<13;
            last=value;
        }
        return (2u<<13)|last;
    }
    template<class Bus,class Map,class Sync>
    static unsigned repeater(Bus &bus,Map map,Sync sync){
        auto core=map(0xc400000,4096);
        if(!core || core[0]!=0x80000001 || (core[1]&8191)!=2048)return 0;
        // HES spmi@c437000 is bus 1. v8 indexes chnl_map and observer
        // by global APID, but chnl_owner is local to each bus.
        const unsigned base=core[1]&8191,count=core[2]&8191;
        if(base!=2048 || !count || count>8192-base)return 6;
        auto ids=map(0xc403000,32768);
        auto owners=map(0xc43b000,32768);
        if(!ids || !owners)return 0;
        auto valid=[&](unsigned i){
            sync();
            return (core[1]&8191)==base && (core[2]&8191)==count &&
                (ids[i]&0x1fff)==0x7fd && !(owners[i-base]&7);
        };
        unsigned id=~0u;
        bool matched=false;
        for(unsigned i=base;i<base+count;i++){
            if((ids[i]&0x1fff)!=0x7fd)continue;
            matched=true;
            if(!valid(i))continue;
            if(id!=~0u)return 1;
            id=i;
        }
        if(id==~0u)return matched?5:2;
        auto page=map(0xc4c0000+((id*32)&~4095u),4096);
        if(!page)return 0;
        auto ch=page+(id*32%4096)/4;
        unsigned last=0;
        for(unsigned pass=0;pass<2;pass++){
            unsigned en=0,status=0;
            if(!valid(id) || !bus.read(ch,0x46,en,sync) ||
               !valid(id) || !bus.read(ch,8,status,sync) ||
               !valid(id) || en==255 || status==255)return 3;
            unsigned value=8|((en>>7)<<1)|(status>>7);
            if(pass && value!=last)return 4;
            last=value;
        }
        return last;
    }
};
}
