#pragma once
#include "usb152.h"
#include "plan153.h"

namespace hesufs {
// The HES lock covers cooperating clients only. Keep observed CB3 out of
// freePages until the platform actually delegates it.
class Start152 {
    friend struct Platform192;
    unsigned busy=0;
    Registry registry{};
    volatile uint32_t *candidate=nullptr;
    Inventory inventory{};
    bool recorded=false;
    Plan153 reservation;
public:
    Start152()=default;
    Start152(const Start152&)=delete;
    template<class Work> bool locked(Work work) {
        if (__atomic_exchange_n(&busy,1u,__ATOMIC_ACQUIRE)) return false;
        work(registry);
        __atomic_store_n(&busy,0u,__ATOMIC_RELEASE);
        return true;
    }
    template<class Sync, class Trial>
    unsigned observe(volatile uint32_t *gr, volatile uint32_t *attr, volatile uint32_t *cb,
                     Usb152::Handoff h, Sync sync, Trial trial, unsigned &valid,
                     Plan153::Request *request=nullptr) {
        unsigned stage=0x40;
        locked([&](Registry &r){
            stage=0x41;
            if(recorded || !gr || !attr || !cb || cb==gr || gr==attr || cb==attr ||
               ((uintptr_t(gr)|uintptr_t(attr)|uintptr_t(cb))&4095) || r.instance ||
               r.usbQuarantined || r.owner || r.exclusive || r.freePages[3] ||
               h.release!=0x13908)return;
            auto read=[&](unsigned off){auto v=gr[off/4];sync();return v;};
            auto routes=inventory.inspect(read,true);
            stage=0x42;
            if(routes.errors || routes.usbMatches || routes.ufsMatches!=1 ||
               routes.ufsRoute || routes.bankZero!=1)return;
            valid=routes.valid;
            uint64_t pair=0;
            auto bank=[&](unsigned off,uint32_t &v){
                if(off==0x100c)v=attr[3];
                else if(off==0x20||off==0x28){
                    pair=*reinterpret_cast<const volatile uint64_t*>(cb+off/4);
                    v=uint32_t(pair);
                }else if(off==0x24||off==0x2c)v=uint32_t(pair>>32);
                else if(!off||off==0x30||off==0x58)v=cb[off/4];
                else return false;
                sync();return true;
            };
            auto idle=[&](){
                auto b=inspect138(inventory,read,bank,h.pre,h.post,h.before,h.after);
                return b.stage==8 && b.mode==0xe0 && b.attr==0x100ff && b.fsr==0x400;
            };
            stage=0x43;
            if(!idle())return;
            r.gr0=gr;r.gr1=attr;r.instance=uintptr_t(this);
            r.usb.sid=0x40;r.ufs.sid=0x60;
            candidate=cb;recorded=true;
            stage=0x44;
            if(locked([](Registry &){}) ||
               Usb152::reserve(r,h,[]{return false;})!=Usb152::denied){
                r.usbQuarantined=true;return;
            }
            if(request){
                stage=0x49;
                if(request->entry!=0x4ffff || request->beforeExit!=0x4ffff)return;
                request->progress=1;
                stage=0x50;
                if(!reservation.take(r,request->packed,request->localAsid))return;
                request->progress=2;
                Plan153 rival;
                stage=0x51;
                if(rival.take(r,request->packed) || rival.drop(r) || !reservation.owns(r)){
                    r.usbQuarantined=true;return;
                }
                request->progress=3;
            }
            bool ok=trial();
            stage=0x45;
            if(!idle() || r.freePages[3] || r.usbBank!=~0u || candidate!=cb){
                r.usbQuarantined=true;return;
            }
            if(request){
                request->progress=4;
                stage=0x52;
                if(!reservation.drop(r) || r.cb3Reservation || r.asid3Reservation){
                    r.usbQuarantined=true;return;
                }
                request->progress=5;
                stage=ok?0x57:0x56;
            }else stage=ok?0x47:0x46;
        });
        return stage;
    }
};
}
