#pragma once
#include "tables.h"
#include "canoe_pool.h"
namespace hesufs {
// For the strict translation provider only. The provider lock covers map,
// completion and unmap. Never reuse a page after uncertain invalidation.
class CanoeIova {
    static constexpr size_t stride=CanoePool::width*4096;
    uint64_t start=0;
    unsigned capacity=0;
    unsigned counts[CanoePool::slots]{};
    uint64_t generation[CanoePool::slots]{};
    bool failed=false;
public:
    static constexpr size_t bytes=stride*CanoePool::staged,wideBytes=stride*CanoePool::slots;
    // Reusing a tag also reuses its IOVA. Retain this token with the request.
    struct Lease { uint64_t bus=0, generation=0; };
    enum Result { Unavailable, Mapped, Quarantined };
    bool attach(Tables &t,uint64_t first,size_t n,uint64_t mask){
        if(start || (n!=bytes && n!=wideBytes) || !t.extendWindow(first,n,mask))return false;
        start=first;capacity=unsigned(n/stride);return true;
    }
    template<class Ops> Result map(Ops &ops,unsigned tag,const CanoePool::Scatter &s,Lease &lease){
        lease={};
        if(failed || !start || tag>=capacity || counts[tag] || generation[tag]==~uint64_t(0) ||
           !s.count || s.count>CanoePool::width)return Unavailable;
        uint64_t addr=start+stride*tag;
        if(!ops.mapClientPages(addr,s))return Unavailable;
        counts[tag]=s.count;
        if(!ops.commit(addr,s.count*4096)){failed=true;return Quarantined;}
        lease={addr,++generation[tag]};return Mapped;
    }
    template<class Ops> bool release(Ops &ops,unsigned tag,const Lease &lease,bool completed){
        if(failed || !start || tag>=capacity || !counts[tag] ||
           lease.generation!=generation[tag] || lease.bus!=start+stride*tag)return false;
        if(!completed || !ops.unmapAndDrain(lease.bus,counts[tag]*4096)){
            failed=true;return false;
        }
        counts[tag]=0;return true;
    }
};
}
