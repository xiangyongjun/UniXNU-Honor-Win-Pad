#pragma once
#include "provider.h"
namespace hesufs {
// Access under Start152::locked. The token reserves CB3 only among HES
// clients. Never publish a table or infer DMA rights from this token.
class Plan153 {
    Registry *held=nullptr;
    uintptr_t instance=0;
    bool paired=false;
    uintptr_t token() const {return uintptr_t(this);}
    static bool idle(const Registry &r) {
        return r.instance && !r.usbQuarantined && !r.owner && !r.exclusive &&
            !r.freePages[3] && r.usbBank==~0u && r.bank==~0u && !r.usbRoot &&
            r.usb.sid==0x40 && r.ufs.sid==0x60 && !r.usb.active &&
            !r.usb.bound && !r.usb.attached && !r.usb.defaultDomain;
    }
public:
    struct Request {
        unsigned packed, entry, beforeExit;
        unsigned progress=0;
        unsigned localAsid=0;
    };
    Plan153()=default;
    Plan153(const Plan153&)=delete;
    bool take(Registry &r,unsigned plan,unsigned asid=0){
        if(held || plan!=0x340 || (asid && asid!=3) || r.cb3Reservation ||
           r.asid3Reservation || !idle(r))return false;
        held=&r;
        instance=r.instance;
        paired=asid==3;
        if(paired)r.asid3Reservation=token();
        r.cb3Reservation=token();
        return true;
    }
    bool owns(const Registry &r) const {
        return held==&r && instance==r.instance && r.cb3Reservation==token() &&
               r.asid3Reservation==(paired?token():0) && idle(r);
    }
    bool drop(Registry &r){
        if(!owns(r))return false;
        if(paired)r.asid3Reservation=0;
        held=nullptr;
        instance=0;
        paired=false;
        r.cb3Reservation=0;
        return true;
    }
};
}
