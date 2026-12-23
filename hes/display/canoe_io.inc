// Included inside the read-only HES desktop driver. All mappings, callbacks
// and the original SPI lease live until reboot, including on an I/O fault.
extern "C++" {
#include <kern/thread_call.h>
#include "../ufs/canoe_mcq.h"
#include "../ufs/canoe_idle.h"
#include "../ufs/canoe_latency.h"
extern "C" uint64_t hes_ufs_wfe_interval;
#ifdef HES_UFS_PIN_ROUTES
#include "../ufs/canoe_routes.h"
#endif
extern "C" unsigned hes_store_check;
#if defined(HES_UFS_IDLE_OPP) && defined(HES_STORE_PROBE)
extern "C" unsigned hes_dock_snapshot[7];
#endif
extern "C" int armcpu_spi_attach(uint32_t,bool,void (*)(void *),void *,uint32_t *,uint64_t *);
extern "C" int armcpu_spi_mask(uint32_t,bool);
#ifdef HES_UFS_WIDE
#include "canoe_esi.inc"
#endif
struct CanoeIO {
    hesufs::CanoeMcq engine{};
    hesufs::CanoeIdle power{};
    hesufs::CanoeLatency latency{};
    unsigned depthInfo=0;
    unsigned base=0,task=0,irqs=0,misses=0,observed=0,irqFailure=0;
    volatile unsigned *mem=nullptr;
    vm_offset_t config=0,door=0,clocks=0;
    IOLock *signal=nullptr;
    thread_call_t wake=nullptr,timer=nullptr;
    uint64_t idleDeadline=0;
    bool attempted=false,interrupts=false;
#ifdef HES_UFS_PIN_ROUTES
    hesufs::CanoeRoutes routes{};
    bool inRead=false;
#endif
    unsigned report[7]{};
    void publish(){
        unsigned flags=unsigned(attempted)|(unsigned(engine.active)<<1)|(unsigned(interrupts)<<2)|
            (unsigned(timer!=nullptr)<<3)|(unsigned(power.sleeping)<<4)|(unsigned(power.disabled)<<5);
#ifdef HES_UFS_PIN_ROUTES
        if(routes.reused)flags|=192;
#endif
#ifdef HES_UFS_S1
        if(hesUfsDomain.attached())
            __atomic_store_n(hesUfsDomain.s1.stats+5,engine.completed,__ATOMIC_RELAXED);
#endif
        const unsigned v[]={flags|(engine.failed<<8)|(engine.cfg>>9<<16),engine.completed,engine.pairs,
            __atomic_load_n(&irqs,__ATOMIC_RELAXED),misses,power.cycles,
            __atomic_load_n(&storageFail,__ATOMIC_RELAXED)};
        for(unsigned i=0;i<7;i++)__atomic_store_n(report+i,v[i],__ATOMIC_RELAXED);
    }
    bool held(){
#ifdef HES_UFS_PIN_ROUTES
        if(inRead){
            if(!current())return false;
            const uint64_t begin=hesDeviceClock();
            auto &inv=jointCb?jointInventory:hesOccupancy.inv;
            __asm__ volatile("dsb sy" ::: "memory");
            bool ok=routes.audit(inv,[](unsigned off){
                return *reinterpret_cast<volatile uint32_t *>(hesGrPage+off);
            },jointCb!=nullptr);
            __asm__ volatile("dsb sy" ::: "memory");
            diskIO.routeTicks+=hesDeviceClock()-begin;
            return ok;
        }
        routes.invalidate();
#endif
        return diskIO.held();
    }
    bool current(){
#ifdef HES_UFS_PIN_ROUTES
        if(inRead && routes.validFor(jointCb!=nullptr))return diskIO.heldCurrent(false);
#endif
        return diskIO.heldCurrent();
    }
    void sync(unsigned n){diskIO.syncBytes=n;diskIO.sync();}
    void syncData(unsigned off,unsigned len){
        vm_offset_t start=diskIO.buf+off;
        if(off>=hesufs::CanoePool::bytes)
            start=reinterpret_cast<vm_offset_t>(engine.extraMem)+(off-hesufs::CanoePool::bytes);
        for(unsigned i=0;i<len;i+=diskIO.stride){
            vm_offset_t addr=start+i;
            __asm__ volatile("dc civac, %0" :: "r"(addr) : "memory");
        }
        __asm__ volatile("dsb sy" ::: "memory");
    }
    void delay(){IODelay(5);}
    bool mapQueues(unsigned off){
        if(off!=0x1000 && off!=0x2000 && off!=0x1c000)return false;
        config=ml_io_map(0x1d84000+off,4096);
        door=ml_io_map(0x1da5000,4096);
        return config && door;
    }
    vm_offset_t addr(unsigned off){
        if(off>=0x21000)return door+off-0x21000;
        if(off>=4096)return config+off-engine.cfg;
        return hesLateHciPage+off;
    }
    unsigned rd(unsigned a){return diskIO.load(addr(a));}
    unsigned snapshotRead(unsigned a){
        return *reinterpret_cast<volatile uint32_t *>(addr(a));
    }
    void snapshotEnd(){__asm__ volatile("dsb sy" ::: "memory");}
    static void put(vm_offset_t p,unsigned value){
        *reinterpret_cast<volatile unsigned *>(p)=value;
        __asm__ volatile("dsb sy" ::: "memory");
    }
    unsigned submittedCommands=0;
    void wr(unsigned a,unsigned v){
        put(addr(a),v);
#ifdef HES_UFS_WIDE
        // SQ tail doorbell, including both concurrent owners. CQ head
        // updates and queue configuration are not submitted commands.
        if(a>=engine.op(0) && a<engine.op(engine.rings) && (a&255)==4)
            __atomic_add_fetch(&submittedCommands,1u,__ATOMIC_RELAXED);
#endif
    }
    unsigned gcc(unsigned a){return diskIO.load(clocks+a);}
    void putGcc(unsigned a,unsigned v){put(clocks+a,v);}
#ifdef HES_UFS_WIDE
    thread_call_t laneWake[2]{};
    IOBufferMemoryDescriptor *ringStorage=nullptr;
    void reserveRings(){
        // Collect the physical extent before the MCQ switch. The private
        // domain replaces its bus address before enabling any ring.
        if(engine.macDepth<4 || diskIO.stride>128 || !held() ||
           (diskIO.load(hesBatchMode)&1) || (rd(4)&255)<3)return;
        IOBufferMemoryDescriptor *storage=IOBufferMemoryDescriptor::inTaskWithPhysicalMask(kernel_task,
            IOOptionBits(kIOMemoryPhysicallyContiguous)|IOOptionBits(kIODirectionInOut),
            engine.extraBytes,0x0000000ffffff000ull);
        if(!storage)return;
        if(storage->prepare()!=kIOReturnSuccess){storage->release();return;}
        IOByteCount length=0;
        auto pa=storage->getPhysicalSegment(0,&length,kIOMemoryMapperNone);
        auto va=static_cast<unsigned *>(storage->getBytesNoCopy());
        if(!pa || !va || length<engine.extraBytes || ((pa|uintptr_t(va))&4095)){
            storage->complete();storage->release();return;
        }
        ringStorage=storage;engine.extraMem=va;engine.extraBus=pa;
    }
    bool esiReady=false,esiActive=false;
    static void notifyLane(thread_call_param_t,thread_call_param_t);
    uint64_t esiAddress=0;
    void prepareEsi(){
        if(!signal || !interrupts || !held() ||
           rd(0x300)!=1 || rd(0x384) || rd(0x388) || (rd(0xe4)>>28)<6)return;
        bool translated=diskIO.load(hesBatchMode)&1;
#ifdef HES_UFS_S1
        if(translated!=hesUfsDomain.attached())return;
#else
        if(translated)return;
#endif
        for(unsigned q=0;q<2;q++){
            laneWake[q]=thread_call_allocate(notifyLane,queueIrqs+q);
            if(!laneWake[q])return;
        }
        hesIts.cfg3=ml_io_map(0x1d86000,4096);
        hesIts.map[0]=ml_io_map(0x17040000,4096);
        if(!hesIts.cfg3 || !hesIts.map[0] || !hesIts.its.setup(hesIts))return;
        unsigned old=diskIO.load(hesIts.cfg3+0x71c);
        if(old==~0u || !held())return;
        uint64_t address=hesIts.its.translator;
#ifdef HES_UFS_S1
        if(translated){
            if(!engine.drained(*this) || !hesUfsDomain.s1.installMsi(hesUfsDomain))return;
            address=hesUfsDomain.s1.msiBus;
        }
#endif
        if(!held() || bool(diskIO.load(hesBatchMode)&1)!=translated)return;
        unsigned vectors=(old&~0x7ff000u)|(31u<<12);
        put(hesIts.cfg3+0x71c,vectors);
        if(diskIO.load(hesIts.cfg3+0x71c)!=vectors){put(hesIts.cfg3+0x71c,old);return;}
        wr(0x384,unsigned(address));wr(0x388,unsigned(address>>32));
        if(rd(0x384)!=unsigned(address) || rd(0x388)!=unsigned(address>>32)){
            wr(0x384,0);wr(0x388,0);put(hesIts.cfg3+0x71c,old);
            return;
        }
        esiAddress=address;
        esiReady=true;
    }
#endif
    // SPI 297 is shared. Read CQIS under signal, acknowledge only observed
    // causes and wake the owner of each affected CQ. Never infer a completion
    // from an interrupt count: the owner re-reads its CQ tail after wakeup.
    bool split=false;
    unsigned queueIrqs[2]{},queueTimeouts[2]{};
    bool queueSleeping[2]{}; // one CQ owner per lane, protected by signal
    void waitQueue(unsigned q,unsigned head,unsigned attempt,bool poll=false){
        bool irq=interrupts && !poll;
        unsigned us=latency.delayUs(attempt,irq);
        if(us<latency.voteUs){
            latency.count(latency.shortChecks);
            IODelay(us);
            return;
        }
        if(us==latency.voteUs)latency.count(latency.deadlines);
        else latency.count(latency.backoffs);
        uint64_t end;
        clock_interval_to_deadline(us,1000,&end);
        IOLockLock(signal);
        unsigned before=__atomic_load_n(queueIrqs+q,__ATOMIC_ACQUIRE);
        if(rd(engine.op(q)+132)==head){
            if(irq)latency.count(latency.irqSleeps);
            queueSleeping[q]=true;
            IOLockSleepDeadline(signal,&queueIrqs[q],end,THREAD_UNINT);
            queueSleeping[q]=false;
            // A short timer racing the deferred IRQ is not evidence of
            // broken routing. Only count a full backoff without an IRQ.
            if(irq && us==1000 && before==__atomic_load_n(queueIrqs+q,__ATOMIC_ACQUIRE) &&
               rd(engine.op(q)+132)!=head){
                ++queueTimeouts[q];
                latency.count(latency.missed);
            }
        }
        IOLockUnlock(signal);
    }
    static void notify(thread_call_param_t ctx,thread_call_param_t){
        auto &s=*static_cast<CanoeIO *>(ctx);
        IOLockLock(s.signal);
        if(s.split
#ifdef HES_UFS_WIDE
           && !s.esiActive
#endif
        ){
            if(s.rd(0x20)&s.engine.event)s.wr(0x20,s.engine.event);
            for(unsigned q=0;q<2;q++){
                unsigned a=s.engine.op(q)+192;
                if(!(s.rd(a)&1))continue;
                s.wr(a,1);
                __atomic_add_fetch(&s.queueIrqs[q],1u,__ATOMIC_RELAXED);
                if(s.queueSleeping[q])IOLockWakeup(s.signal,&s.queueIrqs[q],true);
            }
            if(armcpu_spi_mask(297,false))__atomic_store_n(&s.irqFailure,1u,__ATOMIC_RELEASE);
        }else IOLockWakeup(s.signal,&s.irqs,true);
        IOLockUnlock(s.signal);
    }
    static void interrupt(void *);
    bool arm(unsigned count){
        if(!interrupts)return true;
#ifdef HES_UFS_WIDE
        if(split && esiReady){
            if(!esiAddress || rd(0x384)!=unsigned(esiAddress) ||
               rd(0x388)!=unsigned(esiAddress>>32) || !current())return false;
            wr(0x300,3);
            if(rd(0x300)==3){
                esiActive=true;
                __atomic_store_n(&hesIts.enabled,1u,__ATOMIC_RELEASE);
                for(unsigned q=0;q<count;q++){
                    unsigned a=engine.op(q)+196;
                    wr(a,1);if(rd(a)!=1)return false;
                }
                return !rd(0x24);
            }
            if(rd(0x300)!=1)return false;
            esiReady=false;
        }
#endif
        observed=__atomic_load_n(&irqs,__ATOMIC_ACQUIRE);
        for(unsigned q=0;q<count;q++){
            unsigned a=engine.op(q)+196;
            wr(a,1);if(rd(a)!=1)return false;
        }
        wr(0x24,engine.event);
        return rd(0x24)==engine.event && !armcpu_spi_mask(297,false);
    }
    void wait(unsigned attempt,bool poll=false){
        bool irq=interrupts && !poll;
        unsigned us=latency.delayUs(attempt,irq);
        if(us<latency.voteUs || !signal){
            if(us==1000)diskIO.wait();
            else {++diskIO.shorts;IODelay(us);}
            latency.count(latency.shortChecks);
            return;
        }
        if(us==latency.voteUs)latency.count(latency.deadlines);
        else latency.count(latency.backoffs);
        uint64_t end;
        clock_interval_to_deadline(us,1000,&end);
        IOLockLock(signal);
        if(__atomic_load_n(&irqs,__ATOMIC_ACQUIRE)==observed){
            if(irq)latency.count(latency.irqSleeps);
            IOLockSleepDeadline(signal,&irqs,end,THREAD_UNINT);
        }
        unsigned after=__atomic_load_n(&irqs,__ATOMIC_ACQUIRE);
        if(irq && us==1000 && after==observed && (rd(0x20)&engine.event)){
            ++misses;latency.count(latency.missed);
        }
        observed=after;
        IOLockUnlock(signal);
    }
    bool disarm(unsigned count){
        if(!interrupts)return true;
#ifdef HES_UFS_WIDE
        if(esiActive){
            for(unsigned q=0;q<count;q++){
                unsigned a=engine.op(q)+196;wr(a,0);if(rd(a))return false;
            }
            __atomic_store_n(&hesIts.enabled,0u,__ATOMIC_RELEASE);
            wr(0x300,1);esiActive=false;
            if(misses>=3){esiReady=false;misses=0;}
            return rd(0x300)==1 && !rd(0x24);
        }
#endif
        int mask=armcpu_spi_mask(297,true);
        wr(0x24,0);
        for(unsigned q=0;q<count;q++){
            unsigned a=engine.op(q)+196;
            wr(a,0);if(rd(a))return false;
        }
        if(misses>=3)interrupts=false;
        return !mask && !rd(0x24) && !__atomic_load_n(&irqFailure,__ATOMIC_ACQUIRE);
    }
    static void idle(thread_call_param_t ctx,thread_call_param_t){
        auto &s=*static_cast<CanoeIO *>(ctx);
        hesDiskEnter();
        if(!__atomic_load_n(&storageFail,__ATOMIC_RELAXED) && !s.power.sleeping &&
           mach_absolute_time()>=s.idleDeadline && s.engine.drained(s) && !s.power.enter(s))
            __atomic_store_n(&storageFail,0x74u,__ATOMIC_RELAXED);
        s.publish();
        IOLockUnlock(diskLock);
    }
#ifdef HES_UFS_S1
    bool takeDomain(){
        auto &d=hesUfsDomain;
        if(!held() || !d.s1.activate(d))return false;
        if(d.attached() && engine.extraMem)engine.extraBus=d.s1.extra;
        if((!d.attached() || !hesGenericDMA) && engine.macDepth>16)engine.macDepth=16;
        return held();
    }
#endif
    void start(){
        if(attempted || __atomic_load_n(&hes_store_check,__ATOMIC_ACQUIRE)==0xff)return;
        attempted=true;
        nanoseconds_to_absolutetime(latency.voteUs*1000,&latency.hint);
        base=diskBase;task=unsigned(hesLateHci.task);
        mem=reinterpret_cast<volatile unsigned *>(diskIO.buf);
#ifdef HES_UFS_WIDE
        reserveRings();
#ifdef HES_UFS_S1
        if(held())hesUfsDomain.prepare(base,engine.extraBus,engine.extraMem?engine.extraBytes:0);
#endif
#endif
        if(!engine.start(*this)){publish();return;}
        if(!engine.drained(*this)){engine.fault(14);publish();return;}
        // Report the actual MAC readback after any allocation/ring fallback.
        unsigned configured=1+((rd(0x380)>>8)&0x1ff);
        if(configured!=engine.macDepth){engine.fault(2);publish();return;}
        __atomic_fetch_or(&depthInfo,configured<<16,__ATOMIC_RELEASE);
        signal=IOLockAlloc();
        if(signal)wake=thread_call_allocate(notify,this);
        if(wake){
            unsigned value=0;
            if(armcpu_spi_attach(297,false,interrupt,&spiOwner,&value,nullptr) ||
               armcpu_spi_mask(297,true) || (value&0xff07)!=0xa003){
                engine.fault(15);return;
            }
            hesIrqBound=true;interrupts=true;
        }
#ifdef HES_UFS_IDLE_OPP
        clocks=ml_io_map(0x177000,4096);
        if(clocks)timer=thread_call_allocate(idle,this);
#endif
    }
    bool read(unsigned lba,unsigned pages){
        return transact([&](){return engine.read(*this,lba,pages);});
    }
    template<class Feed> bool stream(Feed &feed){
        return transact([&](){return engine.stream(*this,feed);});
    }
    template<class Work> bool transact(Work work){
        latency.set(hes_ufs_wfe_interval,true);
        bool waking=power.sleeping;
        bool ok=!engine.failed && power.resume(*this);
        if(ok && waking && !engine.drained(*this))ok=engine.fault(14);
        if(ok){
#ifdef HES_UFS_PIN_ROUTES
            inRead=true;
#endif
            ok=work();
#ifdef HES_UFS_PIN_ROUTES
            inRead=false;
#endif
        }
        latency.set(hes_ufs_wfe_interval,false);
        if(!ok){
            if(!engine.failed)engine.fault(16);
            if(hesIrqBound)armcpu_spi_mask(297,true);
            return false;
        }
        // HES stock keeps Hibern8 and scaling off through boot. Dock's first
        // syscall is our desktop milestone, independent of storage accounting.
#if defined(HES_UFS_IDLE_OPP) && defined(HES_STORE_PROBE)
        if(!__atomic_load_n(&hes_dock_snapshot[0],__ATOMIC_RELAXED))return true;
#endif
        if(timer && !power.disabled){
            clock_interval_to_deadline(2000,1000000,&idleDeadline);
            thread_call_enter_delayed(timer,idleDeadline);
        }
        return true;
    }
};
static CanoeIO canoeIO;
#ifdef HES_UFS_WIDE
void HesItsBus::interrupt(unsigned q,unsigned cpu){
    if(q>1 || cpu>=8)return;
    __atomic_fetch_or(hesIts.seen+q,1u<<cpu,__ATOMIC_RELEASE);
    if(!__atomic_load_n(&hesIts.enabled,__ATOMIC_ACQUIRE))return;
    __atomic_add_fetch(&canoeIO.irqs,1u,__ATOMIC_RELAXED);
    __atomic_add_fetch(hesIts.events+q,1u,__ATOMIC_RELAXED);
    thread_call_enter(canoeIO.laneWake[q]);
}
void CanoeIO::notifyLane(thread_call_param_t key,thread_call_param_t){
    auto &s=canoeIO;
    unsigned q=key==s.queueIrqs?0:1;
    IOLockLock(s.signal);
    if(s.split && s.esiActive){
        unsigned a=s.engine.op(q)+192;
        if(s.rd(a)&1)s.wr(a,1);
        __atomic_add_fetch(s.queueIrqs+q,1u,__ATOMIC_RELAXED);
        if(s.queueSleeping[q])IOLockWakeup(s.signal,s.queueIrqs+q,true);
    }
    IOLockUnlock(s.signal);
}
#endif
void CanoeIO::interrupt(void *ctx){
    if(ctx!=&spiOwner || armcpu_spi_mask(297,true))
        __atomic_store_n(&canoeIO.irqFailure,1u,__ATOMIC_RELEASE);
    __atomic_add_fetch(&canoeIO.irqs,1u,__ATOMIC_RELEASE);
    thread_call_enter(canoeIO.wake);
}
}
