#pragma once
#include "usb152.h"
#include "root158.h"
#include "wired.h"
#include "../usb/audit157.h"
namespace hesufs {
// One-shot operation. Caller holds the platform lock. The platform provider
// checks exclusive slot, bank and ASID ownership and a halted USB controller
// on each invocation. A D153 reservation alone is insufficient.
template<class K> class Leased158 {
    Wired<K> mem;
    Tables t;
    uint8_t *root=nullptr,*page=nullptr;
    bool used=false;
public:
    Root158::Result result=Root158::denied;
    template<class Check>
    Usb152::Result run(Registry &r,Usb152::Handoff h,Check platform){
        if(used || !r.instance || !r.exclusive || !r.quiescent || !r.coherent ||
           !r.freePages[3] || !platform(r,3,0x40,3))return Usb152::denied;
        used=true;
        constexpr uint64_t bus=0xa0000000;
        auto cb=r.freePages[3],gr=r.gr0,attr=r.gr1;
        auto id=r.instance;
        uint64_t pa=0;
        auto outcome=Usb152::reserve(r,h,[&](){
            ContextIO io;
            if(!io.bindPages(3,attr,cb))return false;
            root=mem.buildRoot(t,bus);
            if(!root)return false;
            page=mem.pin(4096);
            hesusb::Audit157 audit{};
            if(!page || !mem.physical(page,pa) || !t.mapCoherentRW(bus,pa) ||
               !audit.verify(mem,root,page,true))return false;
            auto read=[&](unsigned off){return gr[off/4];};
            Inventory inv{};
            if(inv.inspect(read,true).errors)return false;
            auto valid=[&](){
                if(!r.exclusive || !r.quiescent || !r.coherent || r.usbQuarantined ||
                   r.instance!=id || r.gr0!=gr || r.gr1!=attr || r.usbBank!=3 ||
                   r.freePages[3] || r.cb3Reservation || r.asid3Reservation || r.owner || r.usbRoot ||
                   r.usb.active || r.usb.bound || r.usb.attached || r.usb.sid!=0x40 ||
                   !platform(r,3,0x40,3))return false;
                auto snapshot=inv.inspect(read,false);
                if(snapshot.errors || snapshot.changed || snapshot.usbMatches ||
                   snapshot.ufsMatches!=1 || snapshot.ufsRoute || snapshot.bankZero!=1 ||
                   gr[515]!=0x40 || gr[771]!=0x20003)return false;
                for(unsigned i=0;i<116;i++)
                    if((inv.match[i]>>31) && (inv.route[i]&0x300ff)==3)return false;
                return true;
            };
            struct Guard {
                decltype(valid) &check;
                Registry &registry;
                bool ownsDetachedUsb3(ContextIO&,const Tables&,uint64_t){return check();}
                void quarantineUsb3(){registry.usbQuarantined=true;}
            } guard{valid,r};
            result=Root158::probe(io,guard,t,pa);
            if(result==Root158::quarantine)return false;
            if(!audit.verify(mem,root,page,true) ||
               !t.update(bus,4096,true,[](uint64_t,size_t){return true;}) ||
               !audit.verify(mem,root,page,false)){
                r.usbQuarantined=true;
                return false;
            }
            return result==Root158::restored;
        });
        if(outcome==Usb152::quarantined){
            if(page)mem.quarantine({page,bus},4096);
            if(root)mem.quarantine({root,0},16384);
            return outcome;
        }
        if(page)mem.unpin(page,4096);
        if(root)mem.unpin(root,16384);
        return outcome;
    }
};
}
