#pragma once
#include <stdint.h>
// Single USB30_PRIM GDSC vote on the observed HES D147 profile.
// No DWC3, PHY, clock branch, SMMU or DMA writes.
struct Usb148 {
    bool waitForClocks=false;
    bool jointStartup=false;
    unsigned mismatch=0;
    unsigned state=0,polls=0,before=~0u,after=~0u,phy=~0u,master=~0u,cfg=~0u,agg=~0u;
    template<class Map,class Sync,class Delay> void probe(Map map,Sync sync,Delay delay){
        auto gcc=map(0x139000);
        auto aux=map(0x150000);
        if(!gcc||!aux){state=1;return;}
        auto sample=[&](){
            phy=aux[6];master=gcc[6];cfg=gcc[0x90/4];agg=gcc[0x94/4];
            sync();
        };
        // Recheck only the passive signature. Never repeat a vote or a failed power-up.
        for(unsigned i=0;;i++){
            before=gcc[1];
            sample();
            mismatch=(before!=0x0222f801u) | ((phy!=0xfa222800u)<<1) |
                     ((master!=0x88000001u)<<2) | (((cfg&0x80000001u)!=1)<<3) |
                     (((agg&0x80000001u)!=1)<<4);
            if(mismatch)state=2;
            else if(gcc[1]!=before||aux[6]!=phy||gcc[6]!=master||
                    gcc[0x90/4]!=cfg||gcc[0x94/4]!=agg)state=3;
            else break;
            // Joint boot can race the platform clock handoff. Wait longer
            // only before the first write, with both pages already mapped.
            if(!waitForClocks || i==(jointStartup?100u:3u))return;
            if(jointStartup && (before==~0u || phy==~0u || master==~0u ||
                               cfg==~0u || agg==~0u))return;
            delay(10);
        }
        gcc[1]=before&~1u;
        sync();
        state=4;
        for(unsigned i=0;i<20;i++){
            delay(1);
            polls++;
            after=gcc[1];
            if(after==~0u||(after&1)){state=5;break;}
            if(after&0x80000000u){
                sync();
                if((gcc[1]&0x80000001u)!=0x80000000u){state=6;break;}
                state=7;break;
            }
        }
        sample();
        // The master branch can unhalt after the power-domain acknowledgement.
        // As on iceland, poll CLOCK_OFF before allowing any DWC3 access. Keep
        // the HES signature and one vote; an unknown profile is never retried.
        if(waitForClocks && state==7){
            for(unsigned i=0;i<4 && master==0x88000001u;i++){
                if(gcc[1]!=0xfa22f800u || phy!=0xfa222800u ||
                   cfg!=0x08000001u || agg!=0x08000001u)return;
                delay(1);
                sample();
            }
        }
        if(state==7&&(master&0x80000001u)==1)state=8;
    }
};
