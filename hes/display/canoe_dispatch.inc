// Queue unrelated reads without holding diskLock. The two lane workers own
// the rings. A consumer keeps its slot through verification and delivery.
extern "C++" {
struct CanoeDispatch {
    hesufs::CanoePool pool{};
    IOLock *gate=nullptr;
    thread_call_t worker=nullptr;
    bool running=false;
    bool sleeping[hesufs::CanoePool::slots]{};
    unsigned queueReport[3]{};
    unsigned issued=0,paired=0,exhausted=0,stats=0;
#ifdef HES_UFS_WIDE
#include "canoe_parallel.inc"
#endif
    static void run(thread_call_param_t ctx,thread_call_param_t){
        static_cast<CanoeDispatch *>(ctx)->drain();
    }
    void start(){
        if(readLimit!=14 || !(gate=IOLockAlloc()))return;
        auto candidate=thread_call_allocate_with_priority(run,this,THREAD_CALL_PRIORITY_KERNEL_HIGH);
        if(!candidate)return;
        IOLockLock(diskLock);
        canoeIO.start();
        if(!canoeIO.engine.active || canoeIO.engine.failed)candidate=nullptr;
#ifdef HES_UFS_WIDE
        // The CPU never writes payload extents after handoff. Clean the
        // inherited contents once, before any reader can acquire a slot.
        if(candidate)for(unsigned i=0;i<4;i++)
            canoeIO.syncData(pool.offset(i),pool.width*4096);
        if(candidate && canoeIO.signal && canoeIO.engine.macDepth>1){
            // XNU kernel-high is serial. The peer needs a separate,
            // parallel group so the coordinator need not sleep to run it.
            peer=thread_call_allocate_with_priority(other,this,THREAD_CALL_PRIORITY_KERNEL);
            if(peer)canoeIO.prepareEsi();
        }
        if(candidate && peer && canoeIO.engine.rings>2 && canoeIO.engine.macDepth>pool.staged)
            pool.clientSlots=canoeIO.engine.macDepth;
#endif
        __atomic_store_n(&worker,candidate,__ATOMIC_RELEASE);
        IOLockUnlock(diskLock);
    }
    // Under gate. Merge only already queued neighbours, retaining each
    // borrower's DMA extent until its own release.
    unsigned take(){
        unsigned id=pool.take();
        if(!pool.n || id==pool.slots)return id;
        auto &a=pool.job[id];
        const auto &b=pool.job[pool.fifo[pool.head]];
        if(!a.client && !b.client && a.lba+a.pages==b.lba && pool.sameGroup(a.lba,a.pages+b.pages) &&
           hesufs::CanoeMcq::allowed(a.lba,a.pages+b.pages,true,true)){
            a.second=pool.take();
            a.extra=b.pages;
        }
        return id;
    }
    unsigned pop(hesufs::CanoePool::Job &job){
        IOLockLock(gate);
        unsigned id=take();
        if(id<pool.slots)job=pool.job[id];
        IOLockUnlock(gate);
        return id;
    }
    void ready(unsigned id){
        IOLockLock(gate);
        unsigned second=pool.job[id].second;
        if(pool.job[id].lba>=61774592)__atomic_add_fetch(&hesTableReads,1u+unsigned(second<pool.slots),__ATOMIC_RELAXED);
        __atomic_add_fetch(&storageReads,pool.job[id].pages+pool.job[id].extra,__ATOMIC_RELAXED);
        __atomic_store_n(&storageLast,pool.job[id].lba,__ATOMIC_RELAXED);
        pool.finish(id,second,true);
        if(sleeping[id])IOLockWakeup(gate,&pool.job[id],true);
        if(second<pool.slots && sleeping[second])IOLockWakeup(gate,&pool.job[second],true);
        IOLockUnlock(gate);
    }
    void drain(){
        IOLockLock(gate);
        for(;;){
            if(!pool.n){running=false;IOLockUnlock(gate);return;}
            IOLockUnlock(gate);
            uint64_t queued=hesDeviceClock();
            IOLockLock(diskLock);
            uint64_t start=hesDeviceClock();
            __atomic_add_fetch(&hesLockTicks,start-queued,__ATOMIC_RELAXED);
            diskIO.routeTicks=0;diskIO.rootRead=true;
            diskIO.shorts=diskIO.sleeps=0;
            unsigned before=canoeIO.engine.pairs;
            bool ok=!__atomic_load_n(&storageFail,__ATOMIC_RELAXED);
#ifdef HES_UFS_WIDE
            bool split=peer!=nullptr;
            if(ok && split)ok=canoeIO.transact([&](){return concurrent();});
            else
#endif
            if(ok)ok=canoeIO.stream(*this);
            diskIO.rootRead=false;
            uint64_t elapsed=hesDeviceClock()-start;
            __atomic_add_fetch(&hesBusyTicks,elapsed,__ATOMIC_RELAXED);
            __atomic_add_fetch(&hesRouteTicks,diskIO.routeTicks,__ATOMIC_RELAXED);
            __atomic_add_fetch(&hesShortPolls,diskIO.shorts,__ATOMIC_RELAXED);
            __atomic_add_fetch(&hesSleepPolls,diskIO.sleeps,__ATOMIC_RELAXED);
            __atomic_add_fetch(&hesReadOps,1u,__ATOMIC_RELAXED);
            if(elapsed>__atomic_load_n(&hesWorstTicks,__ATOMIC_RELAXED))
                __atomic_store_n(&hesWorstTicks,elapsed>0xffffffffull?~0u:unsigned(elapsed),__ATOMIC_RELAXED);
            if(ok){
                __atomic_add_fetch(&issued,1u,__ATOMIC_RELAXED);
                __atomic_add_fetch(&paired,canoeIO.engine.pairs-before,__ATOMIC_RELAXED);
            }else if(!__atomic_load_n(&storageFail,__ATOMIC_RELAXED))
                __atomic_store_n(&storageFail,0x60u+canoeIO.engine.failed,__ATOMIC_RELAXED);
            unsigned peakDepth=canoeIO.engine.peak;
            __atomic_store_n(&stats,((peakDepth&15)<<8)|((peakDepth&16)<<3)|(peakDepth&96)|
                             (canoeIO.engine.refills<<12),__ATOMIC_RELAXED);
#ifdef HES_UFS_WIDE
            __atomic_store_n(queueReport,canoeIO.engine.maximumQueues,__ATOMIC_RELAXED);
            __atomic_store_n(queueReport+1,canoeIO.engine.completedMask,__ATOMIC_RELAXED);
            __atomic_store_n(queueReport+2,canoeIO.engine.pollCompleted,__ATOMIC_RELAXED);
            unsigned pairs=canoeIO.engine.rings/2-1;
            __atomic_store_n(&hesIts.report,((pairs&3)<<29)|((pairs>>2)<<23)|
                (unsigned(canoeIO.engine.pollCompleted!=0)<<31)|(hesIts.its.detail<<26)|(hesIts.its.stage<<20)|(unsigned(canoeIO.esiReady)<<24),__ATOMIC_RELEASE);
#endif
            canoeIO.publish();
            IOLockUnlock(diskLock);
#ifdef HES_PDP_READ_ACTIVITY
            HES_PDP_READ_ACTIVITY();
#endif
            IOLockLock(gate);
            if(!ok){
                pool.finish(0,pool.slots,false);
                for(auto &job:pool.job)IOLockWakeup(gate,&job,false);
            }
        }
    }
};
static CanoeDispatch dispatchIO;
}
extern "C" unsigned hesWideLimit(){return __atomic_load_n(&dispatchIO.worker,__ATOMIC_ACQUIRE)?hesufs::CanoePool::width:0;}
extern "C" unsigned hesAheadCeiling(){
#if defined(HES_UFS_IDLE_OPP) && defined(HES_STORE_PROBE)
    if(__atomic_load_n(&hes_dock_snapshot[0],__ATOMIC_RELAXED))return 128;
#endif
    return 512;
}
static unsigned hesQueueRead(unsigned lba,unsigned pages,bool speculative,unsigned *next=nullptr,
        uint64_t client=0,const hesufs::CanoePool::Scatter *sg=nullptr,uint64_t nextClient=0){
    auto &s=dispatchIO;
    if(next)*next=s.pool.slots;
    if(!hesWideLimit() || !hesufs::CanoeMcq::allowed(lba,pages,true))return s.pool.slots;
    if(nextClient && (next || !client || sg || !hesufs::CanoeMcq::allowed(lba,pages*2,true,true)))
        return s.pool.slots;
    IOLockLock(s.gate);
    if(speculative){
        unsigned available=0;
        for(unsigned i=0;i<4;i++)available+=s.pool.available(i,s.pool.width);
        if(s.pool.n || available<3){IOLockUnlock(s.gate);return s.pool.slots;}
    }
    unsigned slot=s.pool.submit(lba,pages,client,sg,nextClient);
    if(slot==s.pool.slots){
        __atomic_add_fetch(&s.exhausted,1u,__ATOMIC_RELAXED);
        IOLockUnlock(s.gate);return s.pool.slots;
    }
    // Distinct staged buffers may be consumed independently. Direct pairs
    // use the two PRDs in a single tag and never borrow a staging slot.
    if(next && !client && !sg && hesufs::CanoeMcq::allowed(lba,pages*2,true,true) &&
       s.pool.sameGroup(lba,pages*2))*next=s.pool.submit(lba+pages,pages);
    if(!s.running){s.running=true;thread_call_enter(s.worker);}
#ifdef HES_UFS_WIDE
    else if(s.acceptPeer)s.launchPeer();
    else if(s.waiting)IOLockWakeup(s.gate,&s.joined,true);
#endif
    IOLockUnlock(s.gate);
    return slot;
}
extern "C" unsigned hesWideSubmit(unsigned lba,unsigned pages){return hesQueueRead(lba,pages,false);}
extern "C" unsigned hesWidePair(unsigned lba,unsigned pages,unsigned *next){
    return hesQueueRead(lba,pages,false,next);
}
extern "C" unsigned hesWideSpare(unsigned lba,unsigned pages){return hesQueueRead(lba,pages,true);}
static bool hesWaitSlot(unsigned slot,bool direct){
    auto &s=dispatchIO;
    if(slot>=s.pool.slots || !hesWideLimit())return false;
    IOLockLock(s.gate);
    auto &job=s.pool.job[slot];
    while(job.state==s.pool.Queued || job.state==s.pool.Active){
        s.sleeping[slot]=true;
        IOLockSleep(s.gate,&job,THREAD_UNINT);
        s.sleeping[slot]=false;
    }
    bool ok=job.state==s.pool.Ready && bool(job.client)==direct;
    IOLockUnlock(s.gate);
    return ok;
}
extern "C" const unsigned char *hesWideWait(unsigned slot){
    if(!hesWaitSlot(slot,false))return nullptr;
    return reinterpret_cast<const unsigned char *>(diskIO.buf+dispatchIO.pool.offset(slot));
}
extern "C" const unsigned char *hesWideRead(unsigned lba,unsigned pages,unsigned *id){
    if(!id)return nullptr;
    unsigned slot=hesWideSubmit(lba,pages);
    const unsigned char *data=hesWideWait(slot);
    if(data)*id=slot;
    return data;
}
extern "C" void hesWideRelease(unsigned id){
    auto &s=dispatchIO;
    IOLockLock(s.gate);
    s.pool.release(id);
    IOLockUnlock(s.gate);
}
