#pragma once
#include "host.h"
namespace hesufs {
// Strict domain adapter. Ops holds a lease on the UFS-only domain and
// allocates zeroed pinned coherent pages. Never downgrade to a CPU address.
// unmapAndDrain must synchronously invalidate translations before reuse.
// On failure quarantine retains the VA, pages and IOVA until domain teardown.
template<class Ops> struct Mapping {
    Ops &ops;
    void retire(Region &r,size_t length,size_t mapped){
        if(mapped && !ops.unmapAndDrain(r.iova,mapped)){
            ops.quarantine(r,length);
        }else{
            ops.freeIova(r.iova,length);
            ops.unpin(r.cpu,length);
        }
        r={};
    }
    void release(Region &r,size_t length){retire(r,length,length);}
    bool allocate(Region &out,size_t length){
        if(!length || (length&4095) || out.cpu || out.iova)return false;
        Region r={};
        r.cpu=ops.pin(length);
        if(!r.cpu)return false;
        r.iova=ops.reserveIova(length);
        if(!r.iova){
            ops.unpin(r.cpu,length);return false;
        }
        if((r.iova&4095) || (uintptr_t(r.cpu)&4095) ||
           length-1>UINT64_MAX-r.iova){
            retire(r,length,0);return false;
        }
        for(size_t off=0;off<length;off+=4096){
            uint64_t pa=0;
            if(!ops.physical(r.cpu+off,pa) || (pa&4095) ||
               !ops.mapCoherentRW(r.iova+off,pa)){
                retire(r,length,off);return false;
            }
        }
        if(!ops.commit(r.iova,length)){
            release(r,length);return false;
        }
        out=r;return true;
    }
    bool matches(const Domain &domain,uint8_t *cpu,uint64_t bus){
        uint64_t expected=0,actual=0;
        return ops.active(domain) && ops.physical(cpu,expected) &&
               ops.translateRW(bus,actual) && actual==expected;
    }
    bool sync(const Memory &m){return ops.publishCoherent(m);}
};
}
