#pragma once
#include "ep161.h"
namespace hesusb {
// Dedicated coherent page at the second IOVA, distinct from event buffer 0.
// The adapter holds the domain lease and starts a transfer only after arm.
// A failed completion poisons the queue until controller halt and teardown.
class Trb162 {
public:
    struct alignas(4096) Page {
        volatile uint32_t lo,hi,size,ctrl;
        uint8_t pad[48];
        volatile uint8_t bytes[96];
    };
    static_assert(sizeof(Page)==4096 && __builtin_offsetof(Page,bytes)==64);
    static constexpr uint32_t bus=0xa0001000;
private:
    Ep161 ep;
    Page *active=nullptr;
    bool failed=false;
    bool streaming=false,draining=false;
    unsigned expected=0,flags=0,endpoint=0;
public:
    enum Fault : unsigned { clean, badArm, badEvent, badOwner, badAddress,
                            badStatus, residual, badPhase, pendingLimit };
    Fault fault=clean;
    unsigned superseded=0,consecutive=0;
    Trb162()=default;
    explicit Trb162(bool stream):streaming(stream){}
    Trb162(const Trb162&)=delete;
    Ep161::Phase phase()const{return ep.phase;}
    bool arm(Page &p,unsigned physicalEp){
        if(active || failed || (p.ctrl&1))return false;
        unsigned kind=0,n=0,dir=0;
        switch(ep.phase){
        case Ep161::setup:kind=2;n=8;break;
        case Ep161::dataIn:kind=5;n=ep.response().size;dir=1;break;
        case Ep161::statusIn:kind=3;dir=1;break;
        case Ep161::statusOut:kind=4;break;
        default:return false;
        }
        if(physicalEp!=dir || n>sizeof(p.bytes))return false;
        // DWC3 EP0 uses ISP_IMI with IOC and LST on single control TRBs.
        active=&p;endpoint=dir;expected=n;flags=(kind<<4)|(streaming?0xc02:0x802);
        for(unsigned i=0;i<sizeof(p.bytes);++i)
            p.bytes[i]=(dir && i<n)?ep.response().bytes[i]:0;
        p.lo=bus+64;p.hi=0;p.size=n;
        __atomic_store_n(&p.ctrl,flags|1,__ATOMIC_RELEASE);
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
        return true;
    }
    bool complete(uint32_t event,Control160 &c,bool &done,uint16_t vid,uint16_t pid,
                  const Report154 *report){
        auto fail=[&](Fault reason){failed=true;fault=reason;ep.cancel(c);return false;};
        if(failed || !active || (event&0x13ff)!=(0x40u|(endpoint<<1)))return fail(badEvent);
        auto &p=*active;
        if(__atomic_load_n(&p.ctrl,__ATOMIC_ACQUIRE)!=flags)return fail(badOwner);
        if(p.lo!=bus+64 || p.hi)return fail(badAddress);
        const uint32_t size=p.size;
        // SETUP_PENDING is an aborted transfer, never a short successful read.
        // Only the configured diagnostic IN request may take this path.
        if(streaming && (size>>28)==2 && !(size&0x0f000000u) &&
           (size&0xffffffu)<=expected){
            if(draining && ep.phase==Ep161::statusOut){
                ep.cancel(c);draining=false;
            }else{
                if(consecutive>=4)return fail(pendingLimit);
                if(!ep.supersedeReport(c))return fail(badStatus);
                draining=ep.phase==Ep161::statusOut;
                ++consecutive;++superseded;
            }
            active=nullptr;
            return true;
        }
        if(size>>24)return fail(badStatus);
        if(size)return fail(residual);
        active=nullptr;
        if(ep.phase==Ep161::setup){
            uint8_t s[8];
            for(unsigned i=0;i<8;i++)s[i]=p.bytes[i];
            ep.begin(c,s,8,vid,pid,report);
            return true;
        }
        if(!ep.finish(c,endpoint!=0,expected,done))return fail(badPhase);
        if(ep.phase==Ep161::setup)draining=false;
        if(done)consecutive=0;
        return true;
    }
};
}
