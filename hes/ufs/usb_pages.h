#pragma once
#include "../usb/audit157.h"
namespace hesufs {
// Only for the fixed HES event/TRB domain. The USB owner pins the
// allocations and serializes table updates for the entire UFS lease.
class UsbPages {
    uintptr_t domain=0;
    uint64_t pages[6]{};
    uint8_t *root=nullptr,*event=nullptr,*trb=nullptr;
    void *memory=nullptr;
    bool (*verify)(void *,hesusb::Audit157 &,uint8_t *,uint8_t *,uint8_t *)=nullptr;
    bool stale=false;
public:
    UsbPages()=default;
    UsbPages(const UsbPages &)=delete;
    template<class M> bool bind(M &mem,uintptr_t id,uint64_t expected,uint8_t *table,
                                uint8_t *data,uint8_t *transfer){
        if(domain || !id || !table || !data || !transfer ||
           ((uintptr_t(table)|uintptr_t(data)|uintptr_t(transfer))&4095))return false;
        hesusb::Audit157 audit{};
        if(!audit.verify(mem,table,data,true,transfer) || audit.saved[0]!=expected)return false;
        for(unsigned i=0;i<6;i++)pages[i]=audit.saved[i];
        domain=id;root=table;event=data;trb=transfer;memory=&mem;
        verify=[](void *m,hesusb::Audit157 &a,uint8_t *r,uint8_t *e,uint8_t *t){
            return a.verify(*static_cast<M *>(m),r,e,true,t);
        };
        return true;
    }
    bool matches(uintptr_t id,uint64_t expected) const {
        return !stale && domain && domain==id && expected==pages[0];
    }
    bool revalidate(uintptr_t id,uint64_t expected){
        if(stale || !domain)return false;
        hesusb::Audit157 audit{};
        if(id!=domain || expected!=pages[0] || !verify(memory,audit,root,event,trb)){
            stale=true;return false;
        }
        for(unsigned i=0;i<6;i++){
            if(audit.saved[i]!=pages[i])stale=true;
        }
        return !stale;
    }
    bool excludes(uintptr_t id,uint64_t expected,uint64_t pa){
        if(!revalidate(id,expected))return false;
        for(auto pinned:pages)if(pa==pinned)return false;
        return true;
    }
};
}
