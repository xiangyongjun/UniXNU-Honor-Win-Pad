#pragma once
#include "platform192.h"

namespace hesufs {
// One gate per linked HES driver. The platform domain lock must already be
// held. This gate serializes cooperating clients, never grants hardware access.
class Apps193 final {
    inline static unsigned busy=0;
    inline static bool isolated=false;
    struct Guard {
        bool acquired=!__atomic_exchange_n(&busy,1u,__ATOMIC_ACQUIRE);
        Guard()=default;
        Guard(const Guard&)=delete;
        ~Guard(){if(acquired)__atomic_store_n(&busy,0u,__ATOMIC_RELEASE);}
    };
public:
    Apps193()=delete;
    enum Status { unavailable, contention, isolatedDomain, rejected, checked };

    // Local startup diagnostics have no external domain grant.
    template<class Work> static Status observe(Work work){
        Guard lock;
        if(!lock.acquired)return contention;
        if(isolated)return isolatedDomain;
        work();
        return checked;
    }

    // Read only. Do not derive an active UFS domain from an SMR match.
    struct Snapshot { Status status; Client client; };
    static Snapshot ufs(const Registry &r){
        Guard lock;
        if(!lock.acquired)return {contention,{}};
        if(isolated || r.usbQuarantined)return {isolatedDomain,{}};
        if(!r.instance || r.ufs.provider!=r.instance ||
           !r.ufs.attachedToDefault(0x60) || r.ufs.members!=1 || !r.ufs.strict)
            return {unavailable,{}};
        return {checked,r.ufs};
    }

    static Status usb(Start152 &start,Registry &r,Usb152::Handoff handoff,
                      uintptr_t domain,uint64_t epoch,Platform192::Held held,
                      const uint64_t (&pages)[6]){
        Guard lock;
        if(!lock.acquired)return contention;
        if(isolated || r.usbQuarantined)return isolatedDomain;
        if(!held || !epoch || !domain || !r.instance || !r.pageAvailable)return unavailable;
        if(r.ufs.active==domain || r.ufs.defaultDomain==domain)return rejected;
        auto result=Platform192::inspect(start,r,handoff,domain,epoch,held,pages);
        if(r.usbQuarantined || result==Usb152::quarantined){
            isolated=true;
            return isolatedDomain;
        }
        return result==Usb152::complete?checked:rejected;
    }
};
}
