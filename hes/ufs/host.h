#pragma once
#include <stdint.h>
#include <stddef.h>
#include "snapshot.h"

namespace hesufs {
// HES CAP d5c7031f, SDB, 128 standard 16-byte PRDs. Little-endian CPU.
static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__);
enum Pool : unsigned { Data, Management, Transfer, Task, Count };
constexpr unsigned slots=32, tasks=8, stride=1024+128*16;
constexpr size_t bytes[Count]={31*stride,512+4096+2*16,slots*32,tasks*80};
constexpr size_t rounded(unsigned i){return (bytes[i]+4095)&~size_t(4095);}
struct Region { uint8_t *cpu; uint64_t iova; };
struct Memory { Region pool[Count]; };
struct Domain {
    uint32_t sid, members;
    bool apps, attachedDefault, strict, owned, usbIsolated;
    uint64_t mask;
    bool ready() const {
        return apps && sid==0x60 && members==1 && attachedDefault && strict &&
               owned && usbIsolated && mask && !(mask & (mask+1));
    }
};
inline void put32(uint8_t *p,uint32_t v){__builtin_memcpy(p,&v,4);}
inline uint32_t get32(const uint8_t *p){
    uint32_t v;__builtin_memcpy(&v,p,4);return v;
}
inline uint64_t command(const Memory &m,unsigned tag){
    return tag ? m.pool[Data].iova+(tag-1)*stride : m.pool[Management].iova;
}
// Only before the first request. A completed slot may contain controller output.
inline bool pristineLists(const Memory &m){
    if(!m.pool[Transfer].cpu)return false;
    for(unsigned tag=0;tag<slots;tag++){
        auto u=m.pool[Transfer].cpu+32*tag;
        if(get32(u) || get32(u+4) || get32(u+8) || get32(u+12) ||
           (get32(u+16)|(uint64_t(get32(u+20))<<32))!=command(m,tag) ||
           get32(u+24)!=((128u<<16)|(tag?128u:1024u)) ||
           get32(u+28)!=((tag?256u:1152u)<<16))return false;
    }
    return true;
}
// Provider returns distinct, coherent, page-rounded pinned mappings. Verify
// every page against the active domain before changing any descriptor.
template<class Provider> bool prepare(Provider &p,Memory &m,const Domain &d){
    if(!d.ready())return false;
    for(unsigned i=0;i<Count;i++)if(m.pool[i].cpu || m.pool[i].iova)return false;
    unsigned n=0;
    auto unwind=[&](){
        while(n){--n;p.release(m.pool[n],rounded(n));m.pool[n]={};}
        return false;
    };
    for(unsigned i=0;i<Count;i++){
        Region &r=m.pool[i];
        if(!p.allocate(r,rounded(i)))return unwind();
        ++n;
        uintptr_t va=reinterpret_cast<uintptr_t>(r.cpu);
        if(!va || !r.iova || ((va|r.iova)&4095) || r.iova>d.mask ||
           rounded(i)-1>d.mask-r.iova || va>UINTPTR_MAX-(rounded(i)-1))return unwind();
        for(unsigned j=0;j<i;j++){
            auto overlap=[&](uint64_t a,uint64_t b){
                return a<b ? b-a<rounded(i) : a-b<rounded(j);
            };
            if(overlap(r.iova,m.pool[j].iova) ||
               overlap(va,reinterpret_cast<uintptr_t>(m.pool[j].cpu)))return unwind();
        }
        for(size_t off=0;off<rounded(i);off+=4096)
            if(!p.matches(d,r.cpu+off,r.iova+off))return unwind();
    }
    for(unsigned i=0;i<Count;i++)__builtin_memset(m.pool[i].cpu,0,rounded(i));
    for(unsigned tag=0;tag<slots;tag++){
        auto u=m.pool[Transfer].cpu+32*tag;
        uint64_t a=command(m,tag);
        put32(u+16,uint32_t(a));put32(u+20,uint32_t(a>>32));
        put32(u+24,(128u<<16)|(tag?128u:1024u));
        put32(u+28,(tag?256u:1152u)<<16);
    }
    if(!p.sync(m))return unwind();
    if(!pristineLists(m))return unwind();
    return true;
}
struct Completion {
    unsigned transaction,tag,ocs,submitted,completed,returnedCount;
    bool irq,callback,busy;
    bool valid() const {
        return transaction==0x20 && !tag && !ocs && submitted==1 &&
            completed==1 && returnedCount==1 && irq && callback && !busy;
    }
};
enum class Stage {
    Fresh, Resources, Inherited, StopTransfer, StopHce, Variant, Buffers,
    PhyMode, AssertReset, HostBcr, QmpPower, ReleaseReset, PrivateIrq,
    CalibrateHce, Link, Publish, StartBoth, Nop, DeviceInit, Descriptors, RefClock, Ready, NopVerified
};
// Single attempt per controller lifetime. On any failure after publication
// retain all buffers until the backend has proved DMA quiescence.
struct Host {
    Memory memory{};
    Stage stage=Stage::Fresh;
    template<class Backend> bool start(Backend &b){return run<false>(b);}
    // Terminal diagnostic. Retain all mappings even after a valid response.
    template<class Backend> bool verifyNop(Backend &b){return run<true>(b);}
private:
    template<bool onlyNop,class Backend> bool run(Backend &b){
        if(stage!=Stage::Fresh)return false;
        stage=Stage::Resources;
        Domain d=b.acquire();
        if(!d.ready())return false;
        stage=Stage::Inherited;
        if(!b.snapshot().inherited())return false;
        const Stage stop[]={Stage::StopTransfer,Stage::StopHce,Stage::Variant};
        for(Stage s:stop){
            stage=s;if(!b.checked(s))return false;
        }
        stage=Stage::Buffers;
        if(!prepare(b,memory,d))return false;
        const Stage power[]={Stage::PhyMode,Stage::AssertReset,Stage::HostBcr,Stage::QmpPower,
                     Stage::ReleaseReset,Stage::PrivateIrq,Stage::CalibrateHce,Stage::Link};
        for(Stage s:power){
            stage=s;if(!b.checked(s))return false;
        }
        stage=Stage::Publish;
        if(!b.publishStopped(memory))return false;
        stage=Stage::StartBoth;
        if(!b.startAndVerifyBoth(memory))return false;
        stage=Stage::Nop;
        if(!b.nop(memory).valid())return false;
        if constexpr(onlyNop){stage=Stage::NopVerified;return true;}
        const Stage init[]={Stage::DeviceInit,Stage::Descriptors,Stage::RefClock};
        for(Stage s:init){
            stage=s;if(!b.checked(s))return false;
        }
        stage=Stage::Ready;return true;
    }
};
}
