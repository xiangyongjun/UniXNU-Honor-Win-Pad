#pragma once
#include "backend.h"
#include "controller_owner.h"
#include "slot_zero.h"
#include "slot_wait.h"
#include "slot_irq.h"
#include "irq_drain.h"
#include "context-io.h"
#include "domain.h"
#include "fault.h"
#include "provider.h"
#include "tables.h"
#include "tlb.h"
#include "canoe_iova.h"
#include "wired.h"
namespace hesufs {
// Supplied by the board driver. All callbacks run under its owner lock.
struct BoardOps {
    void *context;
    bool (*resetDevice)(void *,bool);
    bool (*resetHost)(void *,bool);
    bool (*waitUs)(void *,unsigned);
    bool (*irqDisabled)(void *);
    bool (*phyPowered)(void *);
    bool (*step)(void *,Stage);
    bool (*linkReady)(void *);
    bool (*enableInterrupts)(void *);
    void *worker;
    void (*enqueue)(void *);
    bool complete() const {
        return context && resetDevice && resetHost && waitUs && irqDisabled &&
            phyPowered && step && linkReady && enableInterrupts && worker && enqueue;
    }
};
// One instance per controller. Platform methods must run under the device
// owner lock. The caller supplies the already mapped HCI page (Device memory).
class Platform : private Aperture, public ContextIO, public Wired<XnuPages> {
    volatile uint32_t *const hci;
    Tables &tables;
    friend class XnuBootstrap;
    volatile uint32_t *bootstrapDist=nullptr;
    bool idleSpi(){
        return idle297([this](unsigned off){
            const uint32_t value=bootstrapDist[off/4];
            platformFence();
            return value;
        });
    }
    ControllerOwner controllerOwner{};
    BoardOps board{};
    bool irqBound=false,attempted=false;
    template<class Fn,class... Args> bool invoke(Fn fn,Args... args){
        return fn && exclusive() && fn(board.context,args...) && exclusive();
    }
    Provider provider;
    StrictDomain strict;
    FaultLine<ContextIO> faultLine;
    Domain leased{};
    CanoeIova clientWindow{};
    Memory published{};
    friend class SlotZero;
    SlotZero firstRequest{};
    SlotWait slotWait{};
    SlotIrq slotIrq{};
    bool prepared = false;
    static void platformFence() {
#if defined(__aarch64__)
        __asm__ volatile("dsb sy" ::: "memory");
#else
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
#endif
    }

  public:
    Platform(volatile uint32_t *page, Tables &owned, Registry &registry)
        : hci(page), tables(owned), provider(registry) {}
    using Aperture::freeIova;
    using Aperture::reserveIova;
    bool leaseWindow(const Domain &d, size_t size) {
        if (!hci || (uintptr_t(hci) & 4095) || size != length())
            return false;
        if (!active(d) || !attach(tables.window(), size, d))
            return false;
        leased = d;
        return true;
    }
    uint32_t read(unsigned offset) {
        auto value = hci[offset / 4];
        platformFence();
        return value;
    }
    void write(unsigned offset, uint32_t value) {
        platformFence();
        hci[offset / 4] = value;
        platformFence();
    }
    bool waitClear(unsigned offset, uint32_t mask, unsigned timeoutUs) {
        for (;;) {
            if (!(read(offset) & mask))
                return true;
            if (timeoutUs < 10 || !waitUs(10))
                return false;
            timeoutUs -= 10;
        }
    }
    bool claimUnused(Grant &g) {
        if (!hci || (uintptr_t(hci) & 4095) || !tables.hesGeometry())
            return false;
        for (unsigned i = 0; i < 4; i++)
            if (!provider.separatePage(tables.tablePage(i)))
                return false;
        if (!noOutstanding() || !provider.claim(*this, g))
            return false;
        // Registry ownership is required first. Reject a stale firmware
        // table or pending fault before the first context write.
        for (unsigned pass = 0; pass < 2; pass++) {
            if (!provider.detachedAndQuiescent(g) || (contextRead(0) & 1) || contextRead(0x30) ||
                (faultStatus() & ~0x600u) || readContext64(0x20) || readContext64(0x28))
                return false;
        }
        return true;
    }
    bool holds(const Grant &g) { return controllerOwner.held() && provider.holds(g); }
    bool detachedAndQuiescent(const Grant &g) { return noOutstanding() && provider.detachedAndQuiescent(g); }
    bool bindFaultIrq(const Grant &g) { return holds(g) && faultLine.bind(*this, g.bank); }
    bool attachStrict(unsigned sid, const Grant &g) {
        return noOutstanding() && faultLine.healthy() && provider.attach(sid, g);
    }
    Clients clients() { return provider.clients(); }
    bool routedTo(unsigned sid, unsigned bank) { return provider.routedTo(sid, bank); }
    Domain acquireDomain() {
        if(!noOutstanding())return {};
        return strict.acquire(*this,tables);
    }
    bool ownsContext(const Domain &d, uint64_t root) {
        return d.ready() && faultLine.healthy() && strict.owns(*this, root);
    }
    unsigned ownedAsid() { return strict.asid(); }
    bool contextOwned(unsigned asid) { return asid == strict.asid() && active(leased); }
    bool invalidateAndWait(uint64_t, size_t) { return syncAsid(*this, ownedAsid()); }
    bool mapCoherentRW(uint64_t bus, uint64_t pa) {
        return active(leased) && provider.separatePage(pa) && tables.mapCoherentRW(bus, pa);
    }
    bool mapClientPages(uint64_t bus,const CanoePool::Scatter &s){
        if(!active(leased) || s.count>CanoePool::width)return false;
        for(unsigned i=0;i<s.count;i++)if(!provider.separatePage(s.pa[i]))return false;
        return tables.mapCoherentPages(bus,s.pa,s.count);
    }
    bool translateRW(uint64_t bus, uint64_t &pa) { return tables.translateRW(bus, pa); }
    bool update(uint64_t bus, size_t n, bool remove) {
        if (!active(leased))
            return false;
        return tables.update(bus, n, remove, [&](uint64_t a, size_t len) {
            platformFence();
            bool done = invalidateAndWait(a, len);
            platformFence();
            return done && active(leased);
        });
    }
    bool commit(uint64_t bus, size_t n) { return update(bus, n, false); }
    bool unmapAndDrain(uint64_t bus, size_t n) { return update(bus, n, true); }
    bool active(const Domain &d) {
        return d.ready() && tables.root() && ownsContext(d, tables.root());
    }
    bool grantClientWindow(uint64_t first,size_t bytes){
        return active(leased) && clientWindow.attach(tables,first,bytes,leased.mask);
    }
    // The descriptor remains wired until releaseClient returns true.
    CanoeIova::Result mapClient(unsigned tag,const CanoePool::Scatter &pages,CanoeIova::Lease &lease){
        return clientWindow.map(*this,tag,pages,lease);
    }
    bool releaseClient(unsigned tag,const CanoeIova::Lease &lease,bool completed){
        return clientWindow.release(*this,tag,lease,completed);
    }
    bool publishCoherent(const Memory &m) {
        if (prepared || !active(leased))
            return false;
        published = m;
        prepared = true;
        platformFence();
        return true;
    }
    bool validMappings(const Memory &m) {
        if (!prepared || !active(leased))
            return false;
        for (unsigned i = 0; i < Count; i++) {
            Region r = m.pool[i];
            if (!r.cpu || r.cpu != published.pool[i].cpu || r.iova != published.pool[i].iova)
                return false;
            for (size_t j = 0; j < rounded(i); j += 4096) {
                uint64_t pa = 0, target = 0;
                if (!physical(r.cpu + j, pa) || !provider.separatePage(pa) ||
                    !translateRW(r.iova + j, target) || pa != target)
                    return false;
            }
        }
        return active(leased);
    }
    bool bindController(void *source,ControllerOwner::Inspect inspect,uint64_t generation){
        return controllerOwner.bind(source,inspect,uintptr_t(hci),uintptr_t(this),generation);
    }
    bool exclusive(){return controllerOwner.held() && active(leased);}
    bool noOutstanding(){
        return controllerOwner.quiet([this](unsigned off){return read(off);});
    }
    bool resetDevice(bool on){return invoke(board.resetDevice,on);}
    bool resetHost(bool on){return invoke(board.resetHost,on);}
    bool waitUs(unsigned us){return invoke(board.waitUs,us);}
    bool irqDisabled(){return invoke(board.irqDisabled);}
    bool phyPowered(){return invoke(board.phyPowered);}
    bool platformStep(Stage stage){
        if(!invoke(board.step,stage))return false;
        if(stage!=Stage::PrivateIrq)return true;
        irqBound=bindBootstrapIrq(board.worker,board.enqueue);
        return irqBound;
    }
    bool linkAndPrivateIrqReady(){return irqBound && invoke(board.linkReady);}
    bool configureInterrupts(){
        return linkAndPrivateIrqReady() && noOutstanding() && !read(0x24) &&
            !read(0x20) && invoke(board.enableInterrupts) && read(0x24)==1 && !read(0x20);
    }
    // Both host and platform must persist through all callbacks and failures.
    bool verifyNop(Host &host,const BoardOps &ops,SlotScheduler scheduler,
                   void *source,ControllerOwner::Inspect inspect,uint64_t generation){
        if(attempted || host.stage!=Stage::Fresh || !ops.complete() || !hci)return false;
        attempted=true;
        if(!bindSlotScheduler(scheduler) || !bindController(source,inspect,generation) ||
           !noOutstanding() || !sample([&](unsigned off){return read(off);}).inherited() ||
           !noOutstanding())return false;
        board=ops;
        Backend<Platform> backend(*this);
        return host.verifyNop(backend);
    }
    Completion submitNop(const Memory &m) {
        if (!exclusive() || !validMappings(m) || !noOutstanding()) return {};
        return issueBootstrapNop(*this,m);
    }
    // Platform binding must retain request storage if completion is uncertain.
    NopEvents exchangeSlotZero(const Memory &m) {
        auto result=firstRequest.exchange(*this,m);
        if(result.busy)slotIrq.cancel();
        return result;
    }
    // Both Platform and the deferred worker must be pinned for kernel life.
    bool bindBootstrapIrq(void *worker,void (*enqueue)(void *)){
        return exclusive() && noOutstanding() && !read(0x24) && !read(0x20) &&
               (!bootstrapDist || (idleSpi() && exclusive() && noOutstanding() &&
                                   !read(0x24) && !read(0x20))) &&
               slotIrq.bind(worker,enqueue);
    }
    // Deferred thread only, under the owner lock. Return the accepted
    // identity to the callback dispatcher. Never acknowledge unrelated bits.
    uint64_t takeSlotInterrupt() {
        const auto id=slotIrq.take();
        if(!id || !exclusive() || !firstRequest.interrupt(id,read(0x20),read(0x58))){
            slotTimeout();
            return 0;
        }
        write(0x20,1);
        if(read(0x20) || !slotIrq.delivered(id)){
            slotTimeout();
            return 0;
        }
        return id;
    }
    // Caller supplies the existing device mapping of the distributor.
    bool drainSlot(volatile uint32_t *dist,uint64_t id,uint64_t end,uint64_t (*now)()){
        if(!dist || (uintptr_t(dist)&4095) || !now || !id || !slotIrq.delivered(id) ||
           now()>=end || !exclusive())return false;
        auto readDist=[&](unsigned off){
            const uint32_t v=dist[off/4];
            platformFence();
            return v;
        };
        if(!drain297(end,readDist,now,[&](){return slotIrq.delivered(id);}))return false;
        return exclusive() && !read(0x20) && !read(0x58) && !read(0x78) &&
               slotIrq.delivered(id) && now()<end;
    }
    bool slotCallback(uint64_t id){return firstRequest.callback(id);}
    bool bindSlotScheduler(SlotScheduler s){return slotWait.bind(s);}
    bool slotReturned(uint64_t id){
        const bool ok=firstRequest.returned(id);
        slotWait.signal(id,ok);
        return ok;
    }
    void slotTimeout(){slotIrq.cancel();firstRequest.expire();slotWait.signal(0,false);}
  private:
    void slotFence(){platformFence();}
    uint64_t slotCookie(){return slotIrq.arm(slotWait.arm());}
    bool waitAndDrainSlot(uint64_t id,unsigned timeoutMs){
        return slotWait.wait(id,timeoutMs) && slotIrq.delivered(id);
    }
};
} // namespace hesufs
