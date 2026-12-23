#pragma once
#include "../ufs/tables.h"
#include "../ufs/usb_pages.h"
#include "trb162.h"
#include "event154.h"

namespace hesusb {
// First XDCI SETUP only. The caller owns the two pinned pages and serializes
// access. This prepares a private mapping, never publishes a context bank.
class XdciSetup243 {
public:
    struct alignas(16) Descriptor { uint64_t payload; uint32_t size,ctrl; };
    struct Addresses { uint32_t events,trb,setup; };
    static_assert(sizeof(Descriptor)==16);
    static constexpr Addresses io{Trb162::bus-4096,Trb162::bus,Trb162::bus+64};
private:
    hesufs::UsbPages pinned;
    uintptr_t domain=0;
    const hesufs::Tables *tables=nullptr;
    Trb162::Page *page=nullptr;
    volatile uint32_t *ring=nullptr;
    uint64_t eventPa=0,transferPa=0;
    Descriptor original{};
    enum State { fresh, prepared, complete, rejected } state=fresh;
    bool valid(){
        uint64_t a=0,b=0;
        return tables && pinned.revalidate(domain,tables->root()) && tables->hesGeometry() && tables->window()==io.events &&
            tables->translateRW(io.events,a) && tables->translateRW(io.trb,b) &&
            a==eventPa && b==transferPa && a!=b;
    }
public:
    XdciSetup243()=default;
    XdciSetup243(const XdciSetup243&)=delete;
    bool ready(){return state==prepared && valid();}
    template<class Mem>
    bool prepare(const hesufs::Tables &t,Mem &mem,uintptr_t owner,uint8_t *root,uint8_t *events,Trb162::Page &transfer,
                 const Descriptor &native,Addresses &out){
        out={};
        if(state!=fresh)return false;
        state=rejected;
        if(!events || (uintptr_t(events)&4095) || !native.payload ||
           native.payload>~uint64_t(0)-7 || native.size!=8 || native.ctrl!=0xc23 ||
           transfer.ctrl || !mem.physical(events,eventPa) ||
           !mem.physical(reinterpret_cast<uint8_t*>(&transfer),transferPa))return false;
        if(!pinned.bind(mem,owner,t.root(),root,events,reinterpret_cast<uint8_t*>(&transfer)))return false;
        domain=owner;
        tables=&t;
        if(!valid())return false;
        ring=reinterpret_cast<volatile uint32_t*>(events);
        original=native;
        page=&transfer;
        for(unsigned i=0;i<8;++i)page->bytes[i]=0;
        page->lo=io.setup;page->hi=0;page->size=8;
        __atomic_store_n(&page->ctrl,original.ctrl,__ATOMIC_RELEASE);
        state=prepared;
        out=io;
        return true;
    }
    // Copy only after an EP0 OUT transfer-complete event and a released TRB.
    // Never dereference the original DMA address as a CPU pointer.
    template<class Ack>
    bool finish(unsigned count,Ack ack,Descriptor &native,uint8_t (&setup)[8]){
        if(state!=prepared)return false;
        state=rejected;
        // Only consume a single initial EP0 completion. Leave all other
        // batches untouched for the controller's normal event dispatcher.
        if(count!=4 || !valid() ||
           __atomic_load_n(&page->ctrl,__ATOMIC_ACQUIRE)!=(original.ctrl&~1u) ||
           page->lo!=io.setup || page->hi || page->size ||
           native.payload!=original.payload || native.ctrl!=original.ctrl ||
           native.size!=original.size)return false;
        uint8_t packet[8];
        for(unsigned i=0;i<8;++i)packet[i]=page->bytes[i];
        EventRing consumer;
        EventRing::Batch batch{};
        // Read the ring once through EventRing and defer hardware ACK until
        // direction, type and completion status have all been validated.
        if(consumer.poll(ring,count,batch,[](unsigned){return true;})!=EventRing::consumed ||
           (batch.last&0x13ff)!=0x40 || !ack(count))return false;
        for(unsigned i=0;i<8;++i)setup[i]=packet[i];
        native.size=0;
        __atomic_store_n(&native.ctrl,original.ctrl&~1u,__ATOMIC_RELEASE);
        state=complete;
        return true;
    }
};
}

namespace hesusb {
// Serialized by the platform USB owner. The lease outlives this object.
// A failed attach may already have exposed the root. Only an acknowledged
// halt, detach and TLB invalidation permits releasing those pages.
template<class Kernel> class SetupDomain243 {
    hesufs::Wired<Kernel> mem;
    hesufs::Tables tables;
    XdciSetup243 transfer;
    uint8_t *root=nullptr,*data=nullptr;
    uintptr_t owner=0;
    uint64_t epoch=0;
    enum Phase { fresh, privatePages, exposed, active, consumed, closed } phase=fresh;
    void release(){
        if(data){__builtin_memset(data,0,8192);mem.unpin(data,8192);data=nullptr;}
        if(root){mem.unpin(root,16384);root=nullptr;}
        phase=closed;
    }
public:
    SetupDomain243()=default;
    SetupDomain243(const SetupDomain243&)=delete;
    ~SetupDomain243(){if(phase==privatePages)release();}
    using Descriptor=XdciSetup243::Descriptor;
    using Addresses=XdciSetup243::Addresses;
    template<class Lease> bool start(Lease &lease,Descriptor &native,Addresses &out){
        out={};
        if(phase!=fresh)return false;
        owner=lease.owner();epoch=lease.epoch();
        if(!owner || !epoch || !lease.held(owner,epoch))return false;
        phase=privatePages;
        constexpr auto io=XdciSetup243::io;
        root=mem.buildRoot(tables,io.events);
        if(!root)return false;
        data=mem.pin(8192);
        uint64_t a=0,b=0;
        Addresses staged{};
        if(!data || !mem.physical(data,a) || !mem.physical(data+4096,b) ||
           !tables.mapCoherentRW(io.events,a) || !tables.mapCoherentRW(io.trb,b) ||
           !transfer.prepare(tables,mem,owner,root,data,*reinterpret_cast<Trb162::Page*>(data+4096),native,staged))
            return false;
        Audit157 audit{};
        if(!audit.verify(mem,root,data,true,data+4096))return false;
        for(auto pa:audit.saved)if(!lease.available(owner,epoch,pa))return false;
        if(!lease.held(owner,epoch) || !audit.verify(mem,root,data,true,data+4096))return false;
        phase=exposed;
        if(!lease.attach(owner,epoch,tables.root()) || !lease.current(owner,epoch,tables.root()) || !transfer.ready())return false;
        phase=active;out=staged;return true;
    }
    // Switch to the standalone control queue before the controller is
    // enabled. The native descriptor has never been submitted.
    template<class Lease,class Run> unsigned control(Lease &lease,Run run){
        if(phase!=active || !lease.current(owner,epoch,tables.root()) || !transfer.ready())return 0;
        phase=consumed;
        auto &page=*reinterpret_cast<Trb162::Page*>(data+4096);
        page.ctrl=0;
        return run(reinterpret_cast<volatile uint32_t*>(data),page,
                   [&](){return lease.current(owner,epoch,tables.root());});
    }
    template<class Lease> bool finish(Lease &lease,unsigned bytes,Descriptor &native,uint8_t (&packet)[8]){
        if(phase!=active)return false;
        phase=consumed;
        return lease.current(owner,epoch,tables.root()) &&
            transfer.finish(bytes,[&](unsigned n){return lease.ack(owner,epoch,n);},native,packet);
    }
    template<class Lease> bool stop(Lease &lease){
        if(phase==fresh || phase==privatePages){release();return mem.empty();}
        if(phase!=active && phase!=consumed && phase!=exposed)return false;
        phase=exposed;
        if(!lease.haltDetachInvalidate(owner,epoch,tables.root()))return false;
        release();return mem.empty();
    }
};
}

namespace hesusb {
// Exercise actual wired pages before any platform lease or hardware handoff.
// Report only a stage, never publish private addresses or simulate an IRQ.
template<class Kernel> unsigned checkSetupPages243(){
    hesufs::Wired<Kernel> mem;
    hesufs::Tables tables;
    constexpr auto io=XdciSetup243::io;
    auto root=mem.buildRoot(tables,io.events);
    if(!root)return 1;
    auto data=mem.pin(8192);
    unsigned result=2;
    if(data){
        result=[&]()->unsigned{
            uint64_t a=0,b=0;
            if(!mem.physical(data,a) || !mem.physical(data+4096,b))return 3;
            if(!tables.mapCoherentRW(io.events,a) || !tables.mapCoherentRW(io.trb,b))return 4;
            XdciSetup243 adapter;
            XdciSetup243::Addresses prepared{};
            auto &page=*reinterpret_cast<Trb162::Page*>(data+4096);
            const XdciSetup243::Descriptor descriptor{b+64,8,0xc23};
            if(!adapter.prepare(tables,mem,uintptr_t(&tables),root,data,page,descriptor,prepared))return 5;
            if(!adapter.ready() || prepared.events!=io.events || prepared.trb!=io.trb ||
               prepared.setup!=io.setup || page.lo!=io.setup || page.hi || page.ctrl!=0xc23 ||
               page.size!=8)return 6;
            Audit157 audit{};
            if(!audit.verify(mem,root,data,true,data+4096) ||
               !audit.verify(mem,root,data,true,data+4096))return 7;
            // No hardware ever saw the root, so no device invalidation is needed.
            if(!tables.update(io.events,8192,true,[](uint64_t,size_t){return true;}) ||
               !audit.verify(mem,root,data,false,data+4096) || adapter.ready())return 8;
            return 9;
        }();
        __builtin_memset(data,0,8192);
        mem.unpin(data,8192);
    }
    mem.unpin(root,16384);
    return mem.empty()?result:10;
}
}
