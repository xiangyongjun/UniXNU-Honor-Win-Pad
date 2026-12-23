#pragma once
#include "start152.h"

namespace hesufs {
// The caller holds the platform owner lock before entering the HES lock.
// No boot argument, firmware bitmap or HES token substitutes for this check.
struct Platform192 {
    using Held = bool (*)(uintptr_t, uintptr_t, uint64_t, unsigned, unsigned, unsigned, unsigned);
    static Usb152::Result inspect(Start152 &start, Registry &platform,
                                  Usb152::Handoff handoff, uintptr_t domain, uint64_t epoch, Held held,
                                  const uint64_t (&pages)[6]) {
        Usb152::Result result=Usb152::denied;
        if(!domain || !epoch || !held || !platform.instance)return result;
        start.locked([&](Registry &local){
            auto cb=platform.freePages[3];
            auto id=platform.instance;
            auto validate=platform.pageAvailable;
            if(!start.recorded || start.candidate!=cb || !local.instance || &local==&platform || !cb || !validate ||
               local.usbQuarantined || local.owner || local.cb3Reservation ||
               local.asid3Reservation || local.usbBank!=~0u || local.bank!=~0u ||
               local.gr0!=platform.gr0 || local.gr1!=platform.gr1 ||
               Usb152::missing(platform,cb))return;
            auto current=[&](){
                return platform.instance==id && platform.pageAvailable==validate &&
                    platform.gr0==local.gr0 && platform.gr1==local.gr1 &&
                    held(id,domain,epoch,3,0x40,3,3); // SMR slot, SID, CB, ASID
            };
            // Four table pages, event buffer and TRB. These remain unpublished.
            auto owned=[&](){
                for(unsigned i=0;i<6;i++){
                    auto pa=pages[i];
                    if(pa<0x80000000ULL || pa>>36 || (pa&4095))return false;
                    for(unsigned j=0;j<i;j++)if(pa==pages[j])return false;
                    if(!current() || !validate(domain,pa))return false;
                }
                return current();
            };
            // Validation callbacks can invalidate the observed bank. Do not let
            // reserve() take a fresh snapshot from a different mapping.
            if(!owned() || platform.instance!=id || platform.pageAvailable!=validate ||
               platform.gr0!=local.gr0 || platform.gr1!=local.gr1 ||
               Usb152::missing(platform,cb))return;
            result=Usb152::reserve(platform,handoff,[&](){
                return platform.usbBank==3 && !platform.freePages[3] && owned();
            });
            if(result==Usb152::quarantined || result==Usb152::trialFailed ||
               (result==Usb152::complete && (!current() || platform.freePages[3]!=cb ||
                 Usb152::missing(platform,cb)))){
                local.usbQuarantined=platform.usbQuarantined=true;
                result=Usb152::quarantined;
            }
        });
        return result;
    }
};
}
