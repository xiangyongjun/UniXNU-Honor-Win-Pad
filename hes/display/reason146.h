#pragma once
#include <stdint.h>
// HES SPMI v8 only. No automatic retries, including after uncertain writes.
struct Reason146 {
    using Reg=volatile uint32_t*;
    Reg core=nullptr,ids=nullptr,owners=nullptr,obs=nullptr,key=nullptr;
    unsigned kid=~0u,before=~0u,after=~0u,status=0,feature=~0u;
    static constexpr unsigned id=0x1d4;
    bool attempted=false;
    unsigned remaining=15;
    bool valid(unsigned i,unsigned ppid) {
        return i<2048 && (ids[i]&0x1fff)==ppid && !(owners[i]&7);
    }
    template<class Sync> bool done(Reg ch,Sync sync){
        sync();
        for(unsigned n=0;n<100000;n++){
            status=ch[2];
            if(status&1){sync();return status==1;}
        }
        return false;
    }
    template<class Sync> bool read(Reg ch,unsigned off,unsigned &v,Sync sync){
        ch[0]=(1u<<27)|(off<<4);
        if(!done(ch,sync))return false;
        v=ch[6]&255;
        return true;
    }
    template<class Map,class Sync,class Sleep,class Psci,class Show>
    unsigned run(Map map,Sync sync,Sleep sleep,Psci psci,Show show){
        if(attempted)return 19;
        attempted=true;
        core=map(0xc400000,4096);
        if(!core||core[0]!=0x80000001||(core[1]&8191)!=2048)return 1;
        ids=map(0xc403000,8192);
        owners=map(0xc42a000,8192);
        if(!ids||!owners||!valid(id,0x71))return 2;
        for(unsigned i=0;i<2048;i++){
            if(i!=id&&valid(i,0x71))return 3;
            if(valid(i,0x13)){
                if(kid!=~0u)return 4;
                kid=i;
            }
        }
        if(kid==~0u)return 5;
        auto observer=[&](unsigned i)->Reg{
            Reg page=map(0xc4c0000+((i*32)&~4095u),4096);
            return page?page+(i*32%4096)/4:nullptr;
        };
        obs=observer(id);key=observer(kid);
        if(!obs||!key)return 6;
        if(!valid(id,0x71)||!read(obs,0x48,before,sync)||before!=0)return 7;
        feature=psci(0x8400000a,0x84000009);
        if(feature!=0)return 8;
        // XNU sleep only. A power-key sample cancels this boot's request.
        const unsigned seconds=remaining==8?8u:15u;
        for(unsigned tick=0;tick<seconds*20;tick++){
            remaining=seconds-tick/20;
            if(tick%20==0)show(0);
            sleep(50);
            unsigned v=0;
            if(!valid(kid,0x13)||!read(key,0x10,v,sync)||v==255)return 9;
            if(v&128)return 10;
        }
        remaining=0;
        Reg page=map(0xc900000+((id*512)&~4095u),4096);
        if(!page)return 11;
        Reg ch=page+(id*512%4096)/4;
        if(!valid(id,0x71)||!read(obs,0x48,before,sync)||before!=0||!valid(id,0x71))return 12;
        unsigned next=(before&1u)|(2u<<1);
        ch[4]=next;
        sync();
        if(!valid(id,0x71))return 13;
        ch[0]=0x48u<<4;
        if(!done(ch,sync))return 14;
        if(!valid(id,0x71)||!read(obs,0x48,after,sync)||after!=next||!valid(id,0x71))return 15;
        show(16);
        sync();
        psci(0x84000009,0);
        return 17;
    }
};
