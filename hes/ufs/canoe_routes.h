#pragma once
#include "routes.h"
namespace hesufs {
// Experimental read-only MCQ. diskLock serializes all known route writers.
// Invalidate on USB transitions and before any non-read controller work.
// External route writers cannot be detected until revalidation or a fault.
struct CanoeRoutes {
    bool pinned=false,withUsb=false,poisoned=false,reused=false;
    void invalidate(){pinned=false;}
    bool validFor(bool usb)const{return pinned && !poisoned && usb==withUsb;}
    template<class Read> __attribute__((noinline)) bool audit(Inventory &inv, Read read,bool usb){
        if(poisoned)return false;
        if(validFor(usb)){
            reused=true;
            if(!read(0x48))return true; // Global fault status, no SMR/S2CR walk.
            poisoned=true;
            return false;
        }
        auto r=inv.comparePinned(read);
        pinned=usb ? (r.distinct(0) && r.valid==inv.expected(true) && r.usbRoute==3 && r.bankZero==1) :
            (!r.errors && !r.changed && !r.usbMatches && r.ufsMatches==1 &&
             !r.ufsRoute && r.bankZero==1 && r.valid==inv.expected(false));
        withUsb=usb;
        poisoned=!pinned;
        return pinned;
    }
};
}
