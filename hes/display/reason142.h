#pragma once
#include <stdint.h>
struct Reason142 {
    unsigned version=0,count=0,id=~0u,owner=~0u,status=0,raw=~0u;
    template<class Map,class Barrier> unsigned read(Map map, Barrier sync) {
        auto core=map(0xc400000,4096);
        if(!core)return 1;
        version=core[0];
        if(version!=0x80000001)return 2;
        count=core[1]&0x1fff;
        // HES reports 2048 entries. Both DT table windows are 0x8000 bytes.
        if(!count||count>2048)return 3;
        const unsigned span=count>1024?8192:4096;
        auto ids=map(0xc403000,span);
        auto owners=map(0xc42a000,span);
        if(!ids||!owners)return 1;
        for(unsigned i=0;i<count;i++){
            if((ids[i]&0x1fff)!=0x71)continue;
            unsigned ee=owners[i]&7;
            if(!ee && owner==0)return 4;
            if(id==~0u||!ee){id=i;owner=ee;}
        }
        if(id==~0u)return 5;
        if(owner)return 6;
        unsigned offset=id*32;
        auto page=map(0xc4c0000+(offset&~4095u),4096);
        if(!page)return 1;
        auto obs=page+(offset&4095)/4;
        if((ids[id]&0x1fff)!=0x71||(owners[id]&7))return 7;
        // Observer READ only. No PMIC write channel is mapped.
        obs[0]=(1u<<27)|(0x48u<<4);
        sync();
        for(unsigned i=0;i<100000;i++){
            status=obs[2];
            if(!(status&1))continue;
            sync();
            if(status&0x7e)return 8;
            if((ids[id]&0x1fff)!=0x71||(owners[id]&7))return 7;
            raw=obs[6]&255;
            return 0;
        }
        return 9;
    }
};
