#pragma once
#include "utmi194.h"
#include "reset178.h"
namespace hesusb {
// Called once, before publishing the peripheral nub, after Usb151 ownership checks.
template<class Barrier,class Delay> struct Hs243 {
    volatile uint32_t *d,*q,*gcc;
    Barrier sync;
    Delay delay;
    bool isolated=false;
    unsigned rejectionPhoto=0;
    // Require two consecutive identical, eligible peripheral profiles.
    // The caller performs preflight (possibly mutating the controller) only once.
    template<class Sample,class Wait>
    unsigned stablePipe(Sample sample,Wait wait){
        unsigned prior=0,error=0;
        for(unsigned i=0;i<4;i++){
            if(i)wait(10);
            unsigned now=sample();
            if(now!=48 && now!=51)error=0xd9020000u|now;
            else if(!exclusivePeripheral(now==51))error=0xd9030000u|now;
            else if(now==prior)return now;
            else {prior=now;error=0xd9040000u|now;continue;}
            prior=0;
        }
        return error;
    }
    bool exclusivePeripheral(bool ss){
        if(isolated || !q || !gcc || !d)return false;
        sync();
        constexpr unsigned clocks[]={10,11,26,27,28};
        for(unsigned i:clocks){
            unsigned v=gcc[i];
            if(v==~0u || (v&0x80000001u)!=(i==28 && !ss?0x80000001u:1u))return false;
        }
        unsigned lane=q[0x830/4];
        return lane!=~0u && bool(lane&(1u<<24))==ss && (q[0x810/4]&0x10100000u)==0x10000000u;
    }
    bool exclusiveHsPeripheral(){return exclusivePeripheral(false);}
    uint32_t read(unsigned off){sync();return q[(off-0xf8000)/4];}
    bool replace(unsigned off,uint32_t expected,uint32_t value){
        if(off!=Utmi194::offset || read(off)!=expected)return false;
        q[0x808/4]=value;
        sync();
        return read(off)==value;
    }
    bool delayUs(unsigned,unsigned){delay();return true;}
    void quarantine(){isolated=true;}
    bool idle(){
        if(!exclusiveHsPeripheral() || d[72]!=0x33313130u || d[68]!=0x102004u)return false;
        Preflight172 p{};
        auto get=[&](unsigned off){return d[off/4];};
        p.sample(get,true);sync();p.sample(get,false);
        return !p.flags && !(d[128]&0x80000040u) && !(d[176]&0x80020000u);
    }
    // Only the disabled, stable inherited address case. No controller reset,
    // no access through the address and no event ring programming here.
    template<class Wait>
    unsigned preflight(volatile uint32_t *gr,volatile uint32_t *cb,Wait wait,bool ss,bool recoverOut=false){
        rejectionPhoto=0;
        if(!exclusivePeripheral(ss) || !gr || !cb)return 1;
        Preflight172 p{};
        auto get=[&](unsigned off){return d[off/4];};
        unsigned changed=0;
        p.sample(get,true);sync();p.sample(get,false,&changed);
        // Only the joint desktop worker opts in. Reuse the halted D178
        // path once. Never clear CMDACT or touch an inherited DMA buffer.
        if(recoverOut && p.flags==0x110){
            wait(10);
            if(!exclusivePeripheral(ss))return 1;
            p.sample(get,false,&changed);
            if(p.flags==0x110){
                Reset178 reset{};
                reset.run(p,d,gr,cb,sync,wait);
                if(reset.stage!=6 || p.flags || !exclusivePeripheral(ss))return 8;
                // Reset may drop the address itself. Recheck both profiles
                // with fresh snapshots even if no explicit detach was needed.
                Preflight172 fresh{};
                fresh.sample(get,true);sync();fresh.sample(get,false);
                if(fresh.flags || d[72]!=0x33313130u || d[68]!=0x102004u ||
                   d[451]!=0x420004u || (d[449] && d[449]!=0xf00000u))return 9;
                return 0;
            }
        }
        if(p.flags==0x100){
            Reset178 cleanup{};
            cleanup.run(p,d,gr,cb,sync,wait);
            if(!cleanup.cleared || cleanup.stage!=6 || p.flags)return 6;
        }else if(p.flags){
            // BE: immediately save both masks from this pair of reads. Do not
            // resample the controller or expose inherited event addresses.
            rejectionPhoto=0xbe000000u|(changed<<12)|p.flags;
            return 7;
        }
        return 0;
    }
    template<class Wait>
    unsigned handoff(volatile uint32_t *gr,volatile uint32_t *cb,Wait wait){
        unsigned error=preflight(gr,cb,wait,false);
        return error?error:start();
    }
    // BA: only after HS handoff. Never change SS lane power or drive VBUS.
    bool validSession(){
        if(!idle() || (d[448]&7) || (read(Utmi194::offset)&0x109)!=9)return false;
        constexpr unsigned index=0x810/4,valid=1u<<20;
        unsigned saved=q[index];
        if((saved&0x10100000u)!=0x10000000u || !idle() || q[index]!=saved)return false;
        q[index]=saved|valid;
        sync();
        bool ok=q[index]==(saved|valid) && (read(Utmi194::offset)&0x109)==9 &&
            !(q[0x830/4]&(1u<<24)) && q[index]==(saved|valid);
        if(!ok){
            if(q[index]==(saved|valid)){q[index]=saved;sync();}
            quarantine();
        }
        return ok;
    }
    unsigned start(){
        if(!idle())return 1;
        const unsigned cfg=d[448],saved=read(Utmi194::offset);
        if((cfg&7)!=5 || (saved&0x109) || !idle() || d[448]!=cfg)return 1;
        unsigned hs=cfg&~7u;
        d[448]=hs;sync();
        if(d[448]!=hs || !idle())return 2;
        auto result=Utmi194::configure(*this);
        if(result!=Utmi194::ready)return 2;
        if(read(Utmi194::offset)!=(saved|9) || !idle() || d[448]!=hs)return 2;
        return 3;
    }
};
}
