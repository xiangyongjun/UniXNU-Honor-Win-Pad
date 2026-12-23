extern "C++" {
#include "../ufs/batch.h"
}
#ifdef HES_ACTIVE_BATCH
#ifdef HES_SYSTEM_ROOT
static unsigned hesRootReady;
#endif
#if defined(HES_JOINT_USB) && defined(HES_SYSTEM_ROOT)
static unsigned hesTableReads,hesReadOps,hesShortPolls,hesSleepPolls;
static uint64_t hesBusyTicks,hesRouteTicks;
#ifdef HES_QUIET_BOOT
static uint64_t hesLockTicks,hesCopyTicks;
#endif
static unsigned hesWorstTicks,hesLinkGears,hesLinkMode;
static inline uint64_t hesDeviceClock(){
    uint64_t ticks;
    __asm__ volatile("isb\n\tmrs %0, cntvct_el0" : "=r"(ticks) :: "memory");
    return ticks;
}
#ifdef HES_QUIET_BOOT
static unsigned hesMediaBegin,hesMediaEnd,hesVolumesEnd;
static unsigned hesBootMs(){
    uint64_t hz;
    __asm__ volatile("mrs %0, cntfrq_el0":"=r"(hz));
    const uint64_t origin=__atomic_load_n(&hes_first_event[0],__ATOMIC_RELAXED);
    const uint64_t now=hesDeviceClock();
    return hz && origin && now>=origin ? unsigned((now-origin)*1000/hz) : ~0u;
}
#endif
extern unsigned hesDemandPages,hesCachePages,hesAheadPages,hesAheadStats[7];
#endif
static unsigned storageState,storageReads,storageFail,storageLast,storageCounts,storageInfo;
unsigned hesPublish(IOService *);
unsigned hesVolumes();
unsigned hesIntegrity();
#endif
#ifdef HES_JOINT_USB
// Only diskLock holders may change or consume this separate CB3 snapshot.
static hesufs::Inventory jointInventory{};
static volatile uint32_t *jointCb;
static uint32_t jointControl,jointLo,jointHi;
#endif
static void batchPanel(volatile uint32_t *s,const hesufs::BatchReport &r){
    for(unsigned i=panelW*1060;i<panelW*1750;i++)s[i]=0xff101d32;
#ifdef HES_SYSTEM_ROOT
    cardText(s,panelW,85,1075,"D121  E9",20,r.stage==8?0xff50efbc:0xffffbd4a);
#else
    cardText(s,panelW,85,1075,"D121  C7",20,r.stage==8?0xff50efbc:0xffffbd4a);
    #endif
    if(r.gears && !r.error)hesRow(s,1204,'A',r.gears,r.linkMode);
    else hesRow(s,1204,'A',r.stage,(r.mismatch<<16)|r.error);
#ifdef HES_ACTIVE_BATCH
    if(storageState){
        hesRow(s,1310,'B',storageState,storageCounts);
        hesRow(s,1416,'C',storageInfo,__atomic_load_n(&storageFail,__ATOMIC_RELAXED));
        hesRow(s,1522,'P',__atomic_load_n(&storageReads,__ATOMIC_RELAXED),__atomic_load_n(&storageLast,__ATOMIC_RELAXED));
        hesRow(s,1628,'E',r.checked,hesIntegrity());
        return;
    }
#endif
    if(r.stage>=0x20 || r.checked){
        hesRow(s,1310,'B',r.last,r.size);
        hesRow(s,1416,'C',r.ocs,r.reply);
        hesRow(s,1522,'P',r.lba,r.sense?r.sense:r.crc);
        hesRow(s,1628,'E',r.checked,r.restored);
        __asm__ volatile("dsb sy" ::: "memory");
        return;
    }
    if(r.stage!=4 && (r.error==0x35 || r.error==14 || r.error==16)){
        hesRow(s,1310,'B',r.raw[0],r.raw[1]);
        hesRow(s,1416,'C',r.raw[2],r.raw[3]);
        hesRow(s,1522,'P',r.raw[4],r.raw[5]);
        hesRow(s,1628,'E',r.raw[6],r.raw[7]);
        __asm__ volatile("dsb sy" ::: "memory");
        return;
    }
    hesRow(s,1310,'B',(r.lanes<<24)|(r.wake<<16)|((r.txBefore&255)<<8)|(r.txAfter&255),r.error?r.reply:r.device);
    hesRow(s,1416,'C',r.ocs,r.header);
    hesRow(s,1522,'P',r.stage==12?r.sense:r.stage>=5 && r.note==1 && !r.door?r.lengths:r.door,((r.initFlag&255)<<24)|(r.polls<<16)|(r.power<<8)|(r.note&0xff));
    hesRow(s,1628,'E',(r.initialPower<<24)|r.status,r.restored);
    __asm__ volatile("dsb sy" ::: "memory");
}
#ifdef HES_UFS_MCQ
static unsigned spiOwner;
static bool hesIrqBound;
#if defined(HES_UFS_WIDE) && defined(HES_JOINT_USB) && defined(HES_SYSTEM_ROOT)
#define HES_UFS_S1 1
static bool hesWideReserved;
#include "canoe_s1.inc"
#endif
#endif
struct BatchIO {
    volatile uint32_t *screen;
    IOService *client;
    vm_offset_t buf;
    unsigned stride;
    unsigned syncBytes=8192;
    uint32_t load(vm_offset_t a){
        uint32_t v=*reinterpret_cast<volatile uint32_t *>(a);
        __asm__ volatile("dsb sy" ::: "memory");
        return v;
    }
    uint32_t read(unsigned off){return load(hesLateHciPage+off);}
    void write(unsigned off,uint32_t val){
        *reinterpret_cast<volatile uint32_t *>(hesLateHciPage+off)=val;
        __asm__ volatile("dsb sy" ::: "memory");
    }
    void sync(){
        for(unsigned i=0;i<syncBytes;i+=stride){
            vm_offset_t addr=buf+i;
            __asm__ volatile("dc civac, %0" :: "r"(addr) : "memory");
        }
        __asm__ volatile("dsb sy" ::: "memory");
    }
    unsigned shorts=0, sleeps=0;
#if defined(HES_JOINT_USB) && defined(HES_SYSTEM_ROOT)
    bool rootRead=false;
    uint64_t routeTicks=0;
#endif
    void shortWait(){++shorts;IODelay(5);}
    void wait(){++sleeps;IOSleep(1);}
    void progress(const hesufs::BatchReport &r){
#ifndef HES_QUIET_BOOT
        batchPanel(screen,r);
#endif
    }
    bool heldCurrent(bool checkRoutes=true){
#ifdef HES_UFS_MCQ
        unsigned spi=armcpu_spi_observe(297);
        if(hesIrqBound ? (spi&~14u)!=0xa1 : spi!=0x81)return false;
        if(!hesObserver->isOpen(client) ||
#else
        if(!hesObserver->isOpen(client) || armcpu_spi_observe(297)!=0x81 ||
#endif
           ((load(hesGrAttr)>>16)&3)!=1)return false;
#ifdef HES_UFS_S1
        if(!hesUfsDomain.held(checkRoutes))return false;
#else
        if(load(hesBatchMode)!=0x0a9f00e0 || load(hesBatchMode+0x58)!=0x400)return false;
#endif
        if(checkRoutes && (load(hesGrPage+0x800)!=0x80000060 || load(hesGrPage+0xc00)))return false;
#ifdef HES_JOINT_USB
        if(jointCb)return (!checkRoutes || (load(hesGrPage+0x80c)==0x80000040 && load(hesGrPage+0xc0c)==3)) &&
            jointCb[0]==jointControl && jointCb[8]==jointLo && jointCb[9]==jointHi &&
            !(jointCb[22]&~0x600u);
#endif
        if(checkRoutes && (load(hesGrPage+0x80c)!=0x40 ||
           load(hesGrPage+0xc0c)!=0x20003))return false;
        return true;
    }
    bool held(){
        if(!heldCurrent())return false;
#ifdef HES_JOINT_USB
#ifdef HES_SYSTEM_ROOT
        if(rootRead){
            // Only the read-only GR0 inventory is grouped. Device reads stay
            // volatile and ordered within this one ml_io_map page. Complete
            // the entire scan before any HCI access, including on failure.
            const uint64_t start=hesDeviceClock();
            auto &inventory=jointCb ? jointInventory : hesOccupancy.inv;
            __asm__ volatile("dsb sy" ::: "memory");
            auto r=inventory.comparePinned([&](unsigned off){
                return *reinterpret_cast<volatile uint32_t *>(hesGrPage+off);
            });
            __asm__ volatile("dsb sy" ::: "memory");
            routeTicks+=hesDeviceClock()-start;
            if(jointCb)return r.distinct(0) && r.valid==inventory.expected(true) && r.usbRoute==3 && r.bankZero==1;
            return !r.errors && !r.changed && !r.usbMatches && r.ufsMatches==1 &&
                   !r.ufsRoute && r.bankZero==1 && r.valid==inventory.expected(false);
        }
#endif
        if(jointCb){
            auto r=jointInventory.inspect([&](unsigned off){return load(hesGrPage+off);},false);
            return r.distinct(0) && r.valid==jointInventory.expected(true) && r.usbRoute==3 && r.bankZero==1;
        }
#endif
        auto r=hesOccupancy.inv.inspect([&](unsigned off){return load(hesGrPage+off);},false);
        return !r.errors && !r.changed && !r.usbMatches && r.ufsMatches==1 && !r.ufsRoute &&
               r.bankZero==1 && r.valid==hesOccupancy.inv.expected(false);
    }
};
#ifdef HES_ACTIVE_BATCH
static BatchIO diskIO{};
static IOLock *diskLock;
#ifdef HES_UFS_WIDE
static bool hesRingsActive;
static unsigned hesDiskWaiters;
#endif
static void hesDiskEnter(){
    IOLockLock(diskLock);
#ifdef HES_UFS_WIDE
    while(hesRingsActive){
        ++hesDiskWaiters;
        IOLockSleep(diskLock,&hesRingsActive,THREAD_UNINT);
        --hesDiskWaiters;
    }
#endif
}
static unsigned diskBase,readLimit=8;
#ifdef HES_UFS_MCQ
#include "canoe_io.inc"
#ifdef HES_UFS_WIDE
#if defined(HES_JOINT_USB) && defined(HES_SYSTEM_ROOT)
#include "canoe_perf.inc"
#endif
#include "canoe_dispatch.inc"
#include "canoe_client.inc"
#ifndef HES_UFS_S1
static bool hesWideReserved;
#endif
#if defined(HES_JOINT_USB) && defined(HES_SYSTEM_ROOT)
extern "C++" {
#include "../ufs/canoe_rsc.h"
struct HesRscWindow {
    volatile unsigned *p;
    unsigned rd(unsigned off){
        unsigned v=p[off/4];
        __asm__ volatile("dsb oshld" ::: "memory");
        return v;
    }
    void wr(unsigned off,unsigned v){
        p[off/4]=v;
        __asm__ volatile("dsb osh" ::: "memory");
    }
    void delay(){IODelay(1);}
};
static unsigned hesRscStats[7]{};
extern "C" void hes_record(const char *);
static void hesBootVote(const hesufs::CanoeIcc &plan){
    IODeviceMemory *mem=IODeviceMemory::withRange(0x18920000,0x10000);
    IOMemoryMap *map=mem?mem->map(kIOMapAnywhere|kIOMapInhibitCache):nullptr;
    if(mem)mem->release();
    hesufs::CanoeRsc r{};
    if(map && map->getLength()>=0x10000 && map->getVirtualAddress()){
        HesRscWindow io{reinterpret_cast<volatile unsigned *>(map->getVirtualAddress())};
        r.boot(io,plan);
    }else r.error=13;
    if(map)map->release();
    unsigned values[]={r.version,r.error,r.readMask,r.raised,r.confirmed,r.originalMc,r.finalMc};
    for(unsigned i=0;i<7;i++)__atomic_store_n(hesRscStats+i,values[i],__ATOMIC_RELEASE);
    if(r.raised && r.error){
        char msg[80];
        snprintf(msg,sizeof msg,"MARK UFS BCM check=%x before=%x after=%x bit29=%x",
                 r.post,r.before,r.after,r.bit29);
        hes_record(msg);
    }
}
}
static unsigned hesBcmPlan[7]{};
static void hesIccFailure(unsigned code,unsigned found=0){
    __atomic_store_n(hesRscStats+1,code,__ATOMIC_RELEASE);
    char msg[64];
    snprintf(msg,sizeof msg,"MARK UFS ICC error=%u found=%x gear=%x",code,found,hesLinkGears);
    hes_record(msg);
}
static void hesPlanUfsBandwidth(){
    // Both HES DTBs reserve the same read-only AOP command database.
    // No RPMh state is changed without the other active AP votes.
    constexpr unsigned size=0x20000;
    auto copy=static_cast<unsigned *>(IOMalloc(size));
    if(!copy)return hesIccFailure(hesufs::CanoeIcc::NoBuffer);
    IODeviceMemory *mem=IODeviceMemory::withRange(0x81c60000,size);
    IOMemoryMap *map=mem?mem->map(kIOMapAnywhere|kIOMapInhibitCache):nullptr;
    if(mem)mem->release();
    if(map && map->getLength()>=size && map->getVirtualAddress()){
        auto raw=reinterpret_cast<volatile const unsigned *>(map->getVirtualAddress());
        for(unsigned i=0;i<size/4;i++)copy[i]=raw[i];
        hesufs::CanoeIcc votes{};
        if(votes.parse(reinterpret_cast<const uint8_t *>(copy),size) && votes.plan(hesLinkGears)){
            for(unsigned i=0;i<7;i++)__atomic_store_n(hesBcmPlan+i,votes.target[i],__ATOMIC_RELEASE);
            hesBootVote(votes);
        }else hesIccFailure(votes.error,votes.found);
    }else hesIccFailure(hesufs::CanoeIcc::NoMap);
    if(map)map->release();
    IOFree(copy,size);
}
#endif
extern "C" void hesWideAfterProbe(){
    if(hesWideReserved && !__atomic_load_n(&storageFail,__ATOMIC_ACQUIRE)){
#if defined(HES_JOINT_USB) && defined(HES_SYSTEM_ROOT)
        hesPlanUfsBandwidth();
        hesPerf.start();
#endif
        dispatchIO.start();
    }
}
#endif
#endif
#ifdef HES_SYSTEM_ROOT
extern "C++" {
#include "../ufs/store_slot.h"
#ifdef HES_STORE_PROBE
#include "../system/store_probe.h"
#endif
// Only the pre-mount board verifier may provision a store. Keep the adapter
// internal and unbound until live GPT, root and tail ownership are verified.
static __attribute__((unused)) bool hesStoreExecuteLocked(const hesstore::Command &cmd,
        uint32_t bytes,uint8_t *dst,const uint8_t *src,hesstore::Completion &reply){
    if(!diskLock || !diskIO.buf || !diskIO.stride ||
       __atomic_load_n(&storageFail,__ATOMIC_RELAXED))return false;
    auto words=reinterpret_cast<volatile uint32_t *>(diskIO.buf);
    bool ok=hesstore::executeSlot(diskIO,words,diskBase,hesLateHci.task,
                                    cmd,bytes,dst,src,reply);
    // Shared slot: never let a root read reuse uncertain DMA after a timeout.
    if(!ok)__atomic_store_n(&storageFail,0x51u,__ATOMIC_RELAXED);
    return ok;
}
}
#endif
#ifdef HES_DESKTOP
// Installed only after all 30 pinned GPT and SHNGROOT samples match.
extern "C" void hesStoreBind();
static bool hesStoreValidated;
extern "C" void hesStoreLock(){hesDiskEnter();}
extern "C" void hesStoreUnlock(){IOLockUnlock(diskLock);}
extern "C" bool hesStoreMedia(){
#ifdef HES_UFS_MCQ
    if(canoeIO.engine.active || canoeIO.engine.failed)return false;
#endif
    return hesStoreValidated && !__atomic_load_n(&storageFail,__ATOMIC_RELAXED) && diskIO.held();
}
extern "C" bool hesStoreIssue(const hesstore::Command &cmd,uint32_t bytes,
    uint8_t *dst,const uint8_t *src,hesstore::Completion &result){
#ifdef HES_STORE_PROBE
    if(!hesstore::headerReadOnly(cmd,bytes,dst,src))return false;
#endif
    return hesStoreMedia() && hesStoreExecuteLocked(cmd,bytes,dst,src,result);
}
#endif
unsigned hesReadLimit(){return readLimit;}
bool hesReadPages(unsigned lba, unsigned char *dst, unsigned pages){
    if(!pages || pages>readLimit || pages>14 || !diskLock || !dst || lba<57510656 || lba>=61807976)return false;
#ifdef HES_QUIET_BOOT
    const uint64_t queued=hesDeviceClock();
#endif
    hesDiskEnter();
#ifdef HES_QUIET_BOOT
    __atomic_add_fetch(&hesLockTicks,hesDeviceClock()-queued,__ATOMIC_RELAXED);
#endif
    bool ok=false;
    if(!__atomic_load_n(&storageFail,__ATOMIC_RELAXED)){
        hesufs::BatchReport result{};
        auto words=reinterpret_cast<volatile uint32_t *>(diskIO.buf);
        diskIO.syncBytes=(1+pages)*4096;
        diskIO.shorts=diskIO.sleeps=0;
#if defined(HES_JOINT_USB) && defined(HES_SYSTEM_ROOT)
        diskIO.routeTicks=0;
        diskIO.rootRead=true;
        const uint64_t started=hesDeviceClock();
#endif
#ifdef HES_UFS_MCQ
        canoeIO.start();
        if(canoeIO.engine.active || canoeIO.engine.failed){
            if(canoeIO.read(lba,pages))result.stage=8;
            else result.error=0x60+canoeIO.engine.failed;
        }else
#endif
        hesufs::batch(diskIO,words,diskBase,hesLateHci.transfer,hesLateHci.task,result,true,true,lba,pages);
#if defined(HES_JOINT_USB) && defined(HES_SYSTEM_ROOT)
        const uint64_t elapsed=hesDeviceClock()-started;
        diskIO.rootRead=false;
        __atomic_add_fetch(&hesRouteTicks,diskIO.routeTicks,__ATOMIC_RELAXED);
        __atomic_add_fetch(&hesBusyTicks,elapsed,__ATOMIC_RELAXED);
        if(elapsed>__atomic_load_n(&hesWorstTicks,__ATOMIC_RELAXED))
            __atomic_store_n(&hesWorstTicks,elapsed>0xffffffffull?~0u:unsigned(elapsed),__ATOMIC_RELAXED);
        if(lba>=61774592)__atomic_add_fetch(&hesTableReads,1u,__ATOMIC_RELAXED);
        __atomic_add_fetch(&hesReadOps,1u,__ATOMIC_RELAXED);
        __atomic_add_fetch(&hesShortPolls,diskIO.shorts,__ATOMIC_RELAXED);
        __atomic_add_fetch(&hesSleepPolls,diskIO.sleeps,__ATOMIC_RELAXED);
#endif
        if(result.stage==8 && !result.error){
#ifdef HES_QUIET_BOOT
            const uint64_t copying=hesDeviceClock();
#endif
            memcpy(dst,reinterpret_cast<void *>(diskIO.buf+4096),4096*pages);
#ifdef HES_QUIET_BOOT
            __atomic_add_fetch(&hesCopyTicks,hesDeviceClock()-copying,__ATOMIC_RELAXED);
#endif
            __atomic_add_fetch(&storageReads,pages,__ATOMIC_RELAXED);
            ok=true;
        }else __atomic_store_n(&storageFail,result.error?result.error:255u,__ATOMIC_RELAXED);
#ifdef HES_UFS_MCQ
        if(canoeIO.engine.active || canoeIO.engine.failed)canoeIO.publish();
#endif
        __atomic_store_n(&storageLast,lba,__ATOMIC_RELAXED);
    }
    IOLockUnlock(diskLock);
    return ok;
}
#endif
// Retain both the memory map and the exclusive client for this RAM boot.
// No allocation, handler or descriptor is reused following an uncertain result.
static void runBatch(volatile uint32_t *screen,hesufs::BatchReport &r){
    static unsigned once;
    if(__atomic_exchange_n(&once,1u,__ATOMIC_ACQ_REL))return;
    r.error=0x20;
    if(!hesBatchMode || !hesObserver || hesExitDelta!=0x01100000 || hesOccupancy.failure ||
       hesOccupancy.counts!=0x202 || hesOccupancy.banks[0]!=5 || hesCheckRange(hesObserver,1)!=1)return;
    uint32_t base=0,tag=0,slot=0,bad=0;
    r.error=0x21;
    if(!PE_parse_boot_argn("heshold117",&slot,sizeof(slot)) || hesDecode117(true,slot,base)!=8 ||
       base<0xbd220000 || !PE_parse_boot_argn("hestag118",&tag,sizeof(tag)) || !tag || tag>0x7fffffff)return;
    r.error=0x22;
    unsigned mappingBytes=65536;
#ifdef HES_UFS_WIDE
    unsigned wide=0;
    if(PE_parse_boot_argn("heswide",&wide,sizeof wide) && wide==1){
        mappingBytes=hesufs::CanoePool::bytes;
        if((base&(mappingBytes-1)) || base>0xc0000000-mappingBytes)return;
    }
#endif
    IODeviceMemory *mem=IODeviceMemory::withRange(base,mappingBytes);
    if(!mem)return;
    IOMemoryMap *m=mem->map(kIOMapAnywhere|kIOMapCopybackCache);
    if(!m || m->getLength()!=mappingBytes || m->getPhysicalAddress()!=base ||
       !m->getVirtualAddress() || (m->getVirtualAddress()&4095))return;
    auto words=reinterpret_cast<volatile uint32_t *>(m->getVirtualAddress());
    hesufs::ExitRecord record{};
    r.error=0x23;
#ifdef HES_UFS_WIDE
    for(unsigned i=16384;i<mappingBytes/4;i++)
        if(words[i]!=((i&1?tag:base)^(0x9e3779b9u*i)))return;
#endif
    if(hesCheck118(words,base,tag,bad)!=8 || !record.capture(words,base,tag) ||
       record.exitDelta() || record.hostProbe() || record.pathProbe() || record.imageProbe()!=1 ||
       record.runtimeProbe()!=1 || (record.data[0]&65535)!=0x8585 ||
       (record.inventory()&0xfffffff)!=0x010f000)return;
    r.error=0x24;
    auto client=new IOService;
    if(!client || !client->init() || !hesObserver->open(client))return;
    uint64_t ctr;
    __asm__ volatile("mrs %0, ctr_el0":"=r"(ctr));
    unsigned stride=4u<<((ctr>>16)&15);
    if(stride<16 || stride>256)return;
    BatchIO io{screen,client,m->getVirtualAddress(),stride};
    r.error=0x25;
    if(!io.held() || record.difference(hesufs::sample([&](unsigned off){return io.read(off);}),
                                      hesLateHci.transfer,hesLateHci.task))return;
    r.error=0;
#ifdef HES_ACTIVE_BATCH
#ifdef HES_UFS_WIDE
    hesufs::batch(io,words,base,hesLateHci.transfer,hesLateHci.task,r,true,true,0,1,true,mappingBytes>65536);
    canoeIO.engine.macDepth=r.queueDepth();
    __atomic_store_n(&canoeIO.depthInfo,r.deviceDepth|(r.unitDepth<<8),__ATOMIC_RELEASE);
#else
    hesufs::batch(io,words,base,hesLateHci.transfer,hesLateHci.task,r,true,true,0,1,true);
#endif
    if(r.stage!=8 || r.error || r.checked!=30 || r.restored)return;
    // Larger bursts on dual-lane HS links, keep the measured 32 KiB baseline otherwise.
    readLimit=hesufs::readPagesForLink(r.gears,r.linkMode);
    diskLock=IOLockAlloc();
    if(!diskLock){r.error=0x50;return;}
    diskBase=base;diskIO=io;
#ifdef HES_QUIET_BOOT
    diskIO.screen=nullptr;
#endif
#if defined(HES_JOINT_USB) && defined(HES_SYSTEM_ROOT)
    hesLinkGears=r.gears;hesLinkMode=r.linkMode;
#endif
    storageState=1;batchPanel(screen,r);
#ifdef HES_DESKTOP
#ifdef HES_UFS_WIDE
    hesWideReserved=mappingBytes>65536 && stride<=128;
#endif
    hesStoreValidated=true;
    hesStoreBind();
#endif
#if defined(HES_QUIET_BOOT) && defined(HES_JOINT_USB)
    hesMediaBegin=hesBootMs();
#endif
    storageState=hesPublish(hesObserver);
#if defined(HES_QUIET_BOOT) && defined(HES_JOINT_USB)
    hesMediaEnd=hesBootMs();
#endif
    batchPanel(screen,r);
#ifdef HES_QUIET_BOOT
    HesBootPoll mediaPoll{12000,100};
    for(unsigned i=0;mediaPoll.left;i++){
        IOSleep(mediaPoll.delay());
        const bool last=!mediaPoll.left;
#else
    for(unsigned i=0;i<120;i++){
        IOSleep(100);
        const bool last=i==119;
#endif
        unsigned volumes=hesVolumes();
#ifdef HES_SYSTEM_ROOT
        if(!(i%5) || volumes==7){
            storageCounts=(i<<16)|(volumes&0xffff);
            batchPanel(screen,r);
        }
        if(volumes<=7 && (volumes&1) && !hesIntegrity())
            __atomic_store_n(&hesRootReady,1u,__ATOMIC_RELEASE);
#endif
        if(volumes==7 || last){storageState|=volumes<<8;break;}
    }
#if defined(HES_QUIET_BOOT) && defined(HES_JOINT_USB)
    hesVolumesEnd=hesBootMs();
#endif
    storageCounts=hesStorageServices(storageInfo);
#else
    hesufs::batch(io,words,base,hesLateHci.transfer,hesLateHci.task,r,true);
#endif
}
