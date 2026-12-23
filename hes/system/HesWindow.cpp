// SPDX-License-Identifier: BSD-2-Clause-Patent
// Late-registered IOBlockStorageDevice subclass serving verified read-only SHNGROOT windows
#include <IOKit/IOLib.h>
#ifdef HES_UFS_WIDE
#include <kern/thread_call.h>
#endif
#ifdef HES_DESKTOP
#include <pexpert/pexpert.h>
#endif
#include <IOKit/IOKitKeys.h>
#include <IOKit/IOBSD.h>
#include <sys/param.h>
#include <libkern/c++/OSNumber.h>
#include <IOKit/storage/IOBlockStorageDevice.h>
#include <IOKit/storage/IOStorageDeviceCharacteristics.h>
#include <IOKit/storage/IOStorageProtocolCharacteristics.h>
#include <libkern/c++/OSDictionary.h>
#include <libkern/c++/OSString.h>
#include <libkern/OSKextLib.h>
extern "C" unsigned hesReadLimit();
#ifdef HES_UFS_WIDE
static thread_call_t hesAheadCall;
static unsigned hesAheadBusy;
extern "C" unsigned hesWideSpare(unsigned,unsigned);
extern "C" unsigned hesWideLimit();
extern "C" int hesWideClient(IOMemoryDescriptor *,uint64_t,unsigned,unsigned,unsigned char **,IOMemoryMap **);
extern "C" unsigned hesAheadCeiling();
extern "C" unsigned hesWideSubmit(unsigned,unsigned);
extern "C" unsigned hesWidePair(unsigned,unsigned,unsigned *);
extern "C" const unsigned char *hesWideWait(unsigned);
extern "C" const unsigned char *hesWideRead(unsigned,unsigned,unsigned *);
extern "C" void hesWideRelease(unsigned);
#endif
extern "C" bool hesReadPages(unsigned,unsigned char *,unsigned);
#include <libkern/crypto/sha2.h>
#include "PagePins.inc"
static_assert(sizeof(pins)==(61774592-57510656)/512*32+1,"verification pages");
static bool matchesPage(const unsigned char *data,const unsigned char *want,unsigned bytes=4096){
    SHA256_CTX ctx;
    unsigned char digest[32];
    SHA256_Init(&ctx);
    SHA256_Update(&ctx,data,bytes);
    SHA256_Final(digest,&ctx);
    return !memcmp(digest,want,32);
}
struct HesWindowSpec { const char *name; unsigned first,limit,table; };

static unsigned integrityFailure;
extern "C" {
unsigned hesDemandPages, hesCachePages, hesAheadPages;
unsigned hesAheadStats[7];
}
extern "C" unsigned hesIntegrity(){return __atomic_load_n(&integrityFailure,__ATOMIC_RELAXED);}
class HesWindow : public IOBlockStorageDevice {
    OSDeclareDefaultStructors(HesWindow)

    HesWindowSpec spec_ = {};
    uint32_t blockBytes_ = 512;
    uint64_t capacityBlks_ = 0;
    IOLock *cacheLock_=nullptr;
    unsigned char *tables_=nullptr;
    unsigned tag_[1024]={};
    static constexpr unsigned dmaSlots_=16;
#ifdef HES_UFS_WIDE
    static constexpr unsigned capacity_=28;
#else
    static constexpr unsigned capacity_=14;
#endif
    unsigned slots_=1024, nextSlot_=0;
    unsigned char *ahead_=nullptr;
    struct Stream {
        unsigned start=0, count=0, demanded=0, next=~0u, stamp=0;
        unsigned adjacent=0, unused=0;
        unsigned speculative=0;
        unsigned consume(unsigned offset,unsigned count,unsigned &debt){
            unsigned mask=((1u<<count)-1)<<offset;
            unsigned used=unused&mask;
            if(used){
                unused&=~used;
                unsigned credit=2u*__builtin_popcount(used);
                debt=credit>=debt?0:debt-credit;
            }
            unsigned hits=__builtin_popcount(speculative&mask);
            speculative&=~mask;
            return hits;
        }
    } streams_[32]{};
    unsigned streamCount_=32;
    unsigned clock_=0, aheadDebt_=0, backgroundDebt_=0;
    unsigned char *scratch_=nullptr;
    unsigned scratchBusy_=0;
#ifdef HES_UFS_WIDE
    // One page group per concurrent reader, allocated on first use. The
    // window is retained through completion. No lock is held over IOMalloc.
    unsigned char *staging_[31]{};
    unsigned scratchMask_=1;
#endif
    unsigned char *acquireScratch(unsigned limit,unsigned &token){
        token=0;
        unsigned available=1;
#ifdef HES_UFS_WIDE
        available=scratchMask_;
#endif
        unsigned busy=__atomic_load_n(&scratchBusy_,__ATOMIC_RELAXED);
        while(scratch_ && (available&~busy)){
            unsigned bit=1u<<__builtin_ctz(available&~busy);
            if(!__atomic_compare_exchange_n(&scratchBusy_,&busy,busy|bit,false,
                                            __ATOMIC_ACQUIRE,__ATOMIC_RELAXED))continue;
            token=bit;
            if(bit==1)return scratch_;
#ifdef HES_UFS_WIDE
            auto &slot=staging_[__builtin_ctz(bit)-1];
            if(!slot)slot=static_cast<unsigned char *>(IOMalloc(capacity_*4096));
            if(slot)return slot;
            __atomic_fetch_and(&scratchBusy_,~bit,__ATOMIC_RELEASE);
            token=0;
            if(limit==capacity_)return nullptr;
#endif
            break;
        }
        return static_cast<unsigned char *>(IOMalloc(limit*4096));
    }
    void releaseScratch(unsigned char *page,unsigned limit,unsigned token){
        if(token)__atomic_fetch_and(&scratchBusy_,~token,__ATOMIC_RELEASE);
        else IOFree(page,limit*4096);
    }
    bool online_ = false;
#ifdef HES_UFS_WIDE
#include "window_ahead.inc"
#endif
    char product_[64] = {};

public:
    unsigned startLBA() const {return online_ ? spec_.first : 0;}
    bool configure(const HesWindowSpec *spec);
    bool start(IOService *provider) override;
    void stop(IOService *provider) override;
    void free() override;

    IOReturn doEjectMedia() override { return kIOReturnUnsupported; }
    IOReturn doFormatMedia(UInt64) override { return kIOReturnNotWritable; }
    UInt32 doGetFormatCapacities(UInt64 *, UInt32) const override { return 0; }
    char *getVendorString() override { return const_cast<char *>("UniXNU-Hes"); }
    char *getProductString() override { return product_[0] ? product_ : const_cast<char *>("UFS Root Window"); }
    char *getRevisionString() override { return const_cast<char *>("1.0"); }
    char *getAdditionalDeviceInfoString() override {
        return const_cast<char *>("HES UFS read-only");
    }
    IOReturn reportBlockSize(UInt64 *value) override { *value = blockBytes_; return kIOReturnSuccess; }
    IOReturn reportEjectability(bool *value) override { *value = false; return kIOReturnSuccess; }
    IOReturn reportMaxValidBlock(UInt64 *value) override { *value = capacityBlks_ ? capacityBlks_ - 1 : 0; return kIOReturnSuccess; }
    IOReturn reportMediaState(bool *present, bool *changed) override {
        *present = online_;
        if (changed) *changed = false;
        return kIOReturnSuccess;
    }
    IOReturn reportRemovability(bool *value) override { *value = false; return kIOReturnSuccess; }
    IOReturn reportWriteProtection(bool *value) override { *value = true; return kIOReturnSuccess; }
    IOReturn doSynchronizeCache() override {
        if (!online_) return kIOReturnNotReady;
        return kIOReturnSuccess;
    }
    IOReturn doSynchronize(UInt64, UInt64, IOOptionBits) override { return doSynchronizeCache(); }
    IOReturn getWriteCacheState(bool *value) override { *value = false; return kIOReturnSuccess; }
    IOReturn setWriteCacheState(bool) override { return kIOReturnUnsupported; }
#ifdef HES_UFS_WIDE
    IOReturn runRead(IOMemoryDescriptor *,UInt64,UInt64,IOStorageAttributes *,IOStorageCompletion *);
#endif
    IOReturn doAsyncReadWrite(IOMemoryDescriptor *buffer, UInt64 block, UInt64 nblks,
                              IOStorageAttributes *attributes, IOStorageCompletion *completion) override;
};

OSDefineMetaClassAndStructors(HesWindow, IOBlockStorageDevice)

bool HesWindow::configure(const HesWindowSpec *spec)
{
    if(!spec || spec->limit<=spec->first)return false;
    spec_=*spec;
    capacityBlks_=UInt64(spec->limit-spec->first)*8;
    snprintf(product_, sizeof(product_), "Hes UFS %s", spec_.name);
    return true;
}

bool HesWindow::start(IOService *provider)
{
    if (!IOBlockStorageDevice::start(provider)) {
        return false;
    }
    if (!capacityBlks_) {
        return false;
    }
    OSDictionary *characteristics = OSDictionary::withCapacity(1);
    OSString *medium = OSString::withCString(kIOPropertyMediumTypeSolidStateKey);
    if (characteristics && medium && characteristics->setObject(kIOPropertyMediumTypeKey, medium)) {
        setProperty(kIOPropertyDeviceCharacteristicsKey, characteristics);
    }
    OSSafeReleaseNULL(medium);
    OSSafeReleaseNULL(characteristics);

    // Publish this internal virtual disk window separately from the physical UFS host.
    OSDictionary *protocol = OSDictionary::withCapacity(2);
    OSString *interconnect = OSString::withCString(kIOPropertyPhysicalInterconnectTypeVirtual);
    OSString *location = OSString::withCString(kIOPropertyInternalKey);
    if (protocol && interconnect && location &&
        protocol->setObject(kIOPropertyPhysicalInterconnectTypeKey, interconnect) &&
        protocol->setObject(kIOPropertyPhysicalInterconnectLocationKey, location)) {
        setProperty(kIOPropertyProtocolCharacteristicsKey, protocol);
    }
    OSSafeReleaseNULL(location);
    OSSafeReleaseNULL(interconnect);
    OSSafeReleaseNULL(protocol);
    setProperty("HesWindowName", spec_.name);
    cacheLock_=IOLockAlloc();
    // Allow one digest group per upper request on the enlarged DMA pool.
#ifdef HES_UFS_WIDE
    unsigned maxBlocks=hesWideLimit()?4096:2048;
#else
    unsigned maxBlocks=2048;
#endif
    const struct { const char *key; uint64_t value; } limits[] = {
        {kIOMaximumBlockCountReadKey,maxBlocks}, {kIOMaximumByteCountReadKey,maxBlocks*512u},
        {kIOMaximumSegmentCountReadKey,maxBlocks/8u}
    };
    for(const auto &limit:limits){
        if(auto number=OSNumber::withNumber(limit.value,64)){
            setProperty(limit.key,number);
            number->release();
        }
    }
    // Each verified 16 KiB table covers 2 MiB. Cap small windows at their
    // actual group count and retain the original fallback on allocation failure.
    unsigned groups=(spec_.limit-spec_.first+511)/512;
    if(groups<slots_)slots_=groups;
    tables_=static_cast<unsigned char *>(IOMalloc(slots_*16384));
    if(!tables_ && slots_>256){
        slots_=256;
        tables_=static_cast<unsigned char *>(IOMalloc(slots_*16384));
    }
    if(!tables_ && slots_>64){
        slots_=64;
        tables_=static_cast<unsigned char *>(IOMalloc(slots_*16384));
    }
    if(!tables_ && slots_>8){
        slots_=8;
        tables_=static_cast<unsigned char *>(IOMalloc(slots_*16384));
    }
    if(!cacheLock_ || !tables_)return false;
    scratch_=static_cast<unsigned char *>(IOMalloc(capacity_*4096));
#ifdef HES_UFS_WIDE
    scratchMask_=~0u;
#endif
    ahead_=static_cast<unsigned char *>(IOMalloc(streamCount_*capacity_*4096));
    if(!ahead_){
        streamCount_=8;
        ahead_=static_cast<unsigned char *>(IOMalloc(streamCount_*capacity_*4096));
    }
    online_ = true;
    registerService();
    return true;
}

void HesWindow::stop(IOService *provider)
{
#ifdef HES_UFS_WIDE
    IOLockLock(cacheLock_);
    stopping_=true;
    IOLockUnlock(cacheLock_);
#endif
    online_ = false;
    IOBlockStorageDevice::stop(provider);
}

void HesWindow::free()
{
    if(cacheLock_)IOLockFree(cacheLock_);
    if(scratch_)IOFree(scratch_,capacity_*4096);
#ifdef HES_UFS_WIDE
    for(auto p:staging_)if(p)IOFree(p,capacity_*4096);
#endif
    if(ahead_)IOFree(ahead_,streamCount_*capacity_*4096);
    if(tables_)IOFree(tables_,slots_*16384);
    IOBlockStorageDevice::free();
}

#ifdef HES_UFS_WIDE
// Boot-lifetime worker handles, bounded across all volumes. A request retains
// its window and descriptor until after the completion callback. The copied
// callback may synchronously submit another request, including on this CPU.
extern "C" { unsigned hesReadClasses[3]{}; }
struct HesReadTask {
    unsigned busy;
    thread_call_t call[3];
    HesWindow *owner;
    IOMemoryDescriptor *buffer;
    UInt64 block,count;
    IOStorageCompletion done;
    static void execute(thread_call_param_t param,thread_call_param_t){
        auto *task=static_cast<HesReadTask *>(param);
        auto *win=task->owner;
        auto *buf=task->buffer;
        IOStorageCompletion callback=task->done;
        auto result=win->runRead(buf,task->block,task->count,nullptr,&callback);
        if(result!=kIOReturnSuccess)callback.action(callback.target,callback.parameter,result,0);
        buf->release();
        win->release();
        __atomic_store_n(&task->busy,0u,__ATOMIC_RELEASE);
    }
};
static HesReadTask hesReadTasks[64]{};
IOReturn HesWindow::doAsyncReadWrite(IOMemoryDescriptor *buffer,UInt64 block,UInt64 nblks,
                                     IOStorageAttributes *attrs,IOStorageCompletion *completion){
    if(!buffer || !completion || !completion->action || !nblks || block>=capacityBlks_ ||
       nblks>capacityBlks_-block || buffer->getLength()<nblks*512)return kIOReturnBadArgument;
    if(!online_)return kIOReturnNotReady;
    if(buffer->getDirection()!=kIODirectionIn)return kIOReturnNotWritable;
    if(hesWideLimit()){
        // The high-priority groups in XNU are serial and already host the
        // coordinator and IRQ callbacks. Keep blocking readers parallel.
        auto priority=attrs?attrs->priority:kIOStoragePriorityDefault;
        unsigned tier=priority>kIOStoragePriorityLow?2:priority>kIOStoragePriorityDefault?1:0;
        auto group=tier==2?THREAD_CALL_PRIORITY_LOW:
                   tier==1?THREAD_CALL_PRIORITY_USER:THREAD_CALL_PRIORITY_KERNEL;
        for(auto &task:hesReadTasks){
            unsigned free=0;
            if(!__atomic_compare_exchange_n(&task.busy,&free,1u,false,__ATOMIC_ACQUIRE,__ATOMIC_RELAXED))continue;
            auto &call=task.call[tier];
            if(!call)call=thread_call_allocate_with_priority(HesReadTask::execute,&task,group);
            if(!call){__atomic_store_n(&task.busy,0u,__ATOMIC_RELEASE);break;}
            retain();buffer->retain();
            task.owner=this;task.buffer=buffer;task.block=block;task.count=nblks;task.done=*completion;
            __atomic_add_fetch(hesReadClasses+tier,1u,__ATOMIC_RELAXED);
            thread_call_enter(call);
            return kIOReturnSuccess;
        }
    }
    return runRead(buffer,block,nblks,nullptr,completion);
}
#else
#define runRead doAsyncReadWrite
#endif
IOReturn HesWindow::runRead(IOMemoryDescriptor *buffer, UInt64 block, UInt64 nblks,
                                            IOStorageAttributes *, IOStorageCompletion *completion)
{
    if(!buffer || !completion || !completion->action || !nblks || block>=capacityBlks_ ||
       nblks>capacityBlks_-block || buffer->getLength()<nblks*512)return kIOReturnBadArgument;
    if(!online_)return kIOReturnNotReady;
    if(buffer->getDirection()!=kIODirectionIn)return kIOReturnNotWritable;
    unsigned limit=hesReadLimit();
    if(!limit || limit>14)return kIOReturnBadArgument;
#ifdef HES_UFS_WIDE
    const unsigned legacy=limit,wide=hesWideLimit();
    unsigned following=dmaSlots_;
    bool quarantined=false;
    if(wide && wide<=capacity_)limit=wide;
#endif
    // Never wait for a nested or concurrent request to return the staging buffer.
    unsigned scratchToken=0;
    auto page=acquireScratch(limit,scratchToken);
    if(!page)return kIOReturnNoMemory;

#ifdef HES_UFS_WIDE
    bool predict=wide==capacity_ && ahead_ && streamCount_>=24;
    unsigned token=predict?trackBegin(block,nblks):0;
#endif
    UInt64 done=0;
    IOReturn status=kIOReturnSuccess;
    while(done<nblks*512){
        UInt64 offset=block*512+done;
        unsigned skip=offset&4095;
        unsigned index=offset>>12;
        unsigned group=index/512;
        unsigned char digest[capacity_*32];
        unsigned pages=512-index%512;
        if(pages>limit)pages=limit;
        UInt64 remaining=nblks*512-done;
        unsigned available=pages;
        unsigned take=pages*4096-skip;
        if(take>remaining)take=remaining;
        pages=(skip+take+4095)/4096;
        IOLockLock(cacheLock_);
        // The table slot can be evicted while data is in flight. Take a
        // digest snapshot on hits and look up the tag again before publishing.
        auto lookup=[&](){
            for(unsigned i=0;i<slots_;++i)if(tag_[i]==group+1)return i;
            return slots_;
        };
        auto publish=[&](const unsigned char *src){
            unsigned slot=lookup();
            if(slot==slots_){
                for(slot=0;slot<slots_ && tag_[slot];++slot){}
                if(slot==slots_)slot=nextSlot_++%slots_;
                memcpy(tables_+slot*16384,src,16384);
                tag_[slot]=group+1;
            }
            return slot;
        };
        unsigned slot=lookup();
        unsigned pin=(spec_.first-57510656)/512+group;
        unsigned tableLba=spec_.table+4*group;
#ifdef HES_UFS_WIDE
        // Submit first, without waiting. Data can use the other ring while
        // the table is outstanding. Do not hold the cache lock over I/O.
        unsigned pending=dmaSlots_;
        if(slot==slots_ && wide){
            IOLockUnlock(cacheLock_);
            pending=hesWideSubmit(tableLba,4);
            IOLockLock(cacheLock_);
            if(pending>=dmaSlots_)slot=lookup();
        }
        if(pending>=dmaSlots_)
#endif
        if(slot==slots_){
            IOLockUnlock(cacheLock_);
            if(limit<4 || !hesReadPages(tableLba,page,4) ||
               !matchesPage(page,pins+pin*32,16384)){
                __atomic_store_n(&integrityFailure,tableLba,__ATOMIC_RELAXED);
                status=kIOReturnIOError;
                break;
            }
            IOLockLock(cacheLock_);
            slot=publish(page);
        }
        // Only speculate after adjacent small requests. Never cross a digest group.
        unsigned fetch=pages;
        // A wider request can straddle the tail of a previous read-ahead.
        // Reuse both edges under the lock, keeping one contiguous DMA range.
        unsigned cached=0, cachedTail=0, firstHits=0;
        unsigned selected=0, ticket=0;
        if(ahead_){
            unsigned victim=0, age=0, adjacent=streamCount_;
            for(unsigned k=0;k<streamCount_;k++){
                const Stream &st=streams_[k];
                unsigned distance=index-st.start;
                if(distance<st.count && st.count-distance>cached){
                    selected=k;
                    cached=st.count-distance;
                }
                if(index==st.next)adjacent=k;
                unsigned elapsed=clock_-st.stamp;
                if(elapsed>age){victim=k;age=elapsed;}
            }
            if(!cached)selected=adjacent<streamCount_ ? adjacent : victim;
            Stream &st=streams_[selected];
            if(cached){
                if(cached>pages)cached=pages;
                firstHits+=st.consume(index-st.start,cached,aheadDebt_);
                memcpy(page,ahead_+(selected*capacity_+index-st.start)*4096,cached*4096);
                // A wider request can cover several previously filled slots.
                // Consume only contiguous hits under cacheLock_. Stop at the
                // first hole, keeping a single contiguous DMA suffix and the
                // same digest check for every page before delivery.
                while(cached<pages){
                    unsigned joinedPages=0,source=0;
                    for(unsigned k=0;k<streamCount_;++k){
                        const Stream &run=streams_[k];
                        unsigned at=index+cached-run.start;
                        if(at<run.count && run.count-at>joinedPages){
                            source=k;
                            joinedPages=run.count-at;
                        }
                    }
                    if(!joinedPages)break;
                    if(joinedPages>pages-cached)joinedPages=pages-cached;
                    const Stream &run=streams_[source];
                    unsigned at=index+cached-run.start;
                    firstHits+=streams_[source].consume(at,joinedPages,aheadDebt_);
                    memcpy(page+cached*4096,ahead_+(source*capacity_+at)*4096,joinedPages*4096);
                    cached+=joinedPages;
                }
            }
            // Walk backwards from the last requested page. Stop at the first
            // gap so even a fragmented hit never causes extra submissions.
            while(cached+cachedTail<pages){
                unsigned end=index+pages-cachedTail, span=0, source=0;
                for(unsigned k=0;k<streamCount_;++k){
                    const Stream &run=streams_[k];
                    unsigned n=end-run.start;
                    if(n<=run.count && n>span){span=n;source=k;}
                }
                if(!span)break;
                const Stream &run=streams_[source];
                if(span>pages-cachedTail-cached)span=pages-cachedTail-cached;
                firstHits+=streams_[source].consume(end-run.start-span,span,aheadDebt_);
                cachedTail+=span;
                memcpy(page+(pages-cachedTail)*4096,
                       ahead_+(source*capacity_+end-span-run.start)*4096,span*4096);
            }
            // Only independent aligned requests train a stream. Consecutive
            // DMA slices of a single request say nothing about the next one.
            if(index!=st.next || skip || (take&4095))st.adjacent=0;
            else if(!done && st.adjacent<3)++st.adjacent;
            if(!done && !cachedTail && cached<pages && st.adjacent && pages<=limit/2){
                // Let a few new streams probe at full width. After repeated
                // misses start at legacy width on the third request, then
                // widen on the fourth. A page repays the budget only once.
                if(st.adjacent>=3 || (aheadDebt_<5*limit && (clock_-st.stamp<4 || st.adjacent>=2)))
                    fetch=available;
                else if(st.adjacent==2)
                    fetch=available<14?available:14;
            }
            if(!cached)st.count=0;
            st.next=index+pages;
            ticket=st.stamp=++clock_;
        }
#ifdef HES_UFS_WIDE
        // One slice ahead, only within the current verified group and
        // caller's actual extent. Leave at least two pool slots for peers.
        bool pipeline=wide && pending>=dmaSlots_ && pages==limit && !cached && !cachedTail &&
            remaining-take>=UInt64(limit)*4096 && index%512+2*limit<=512;
        if(pipeline && ahead_)for(unsigned k=0;k<streamCount_;k++){
            auto &st=streams_[k];
            if(st.count && st.start<index+2*limit && st.start+st.count>index+limit){
                pipeline=false;break;
            }
        }
        // A full pair fits within this digest group. No cached data occupies
        // the scratch buffer, so snapshot the second half there under the
        // same lock without adding another large array to the kernel stack.
        const bool clientPair=pipeline && slot<slots_ && following>=dmaSlots_ &&
            pending>=dmaSlots_ && !skip && !(done&4095) && limit==capacity_ && fetch==pages;
        if(clientPair)memcpy(page,tables_+slot*16384+(index%512+pages)*32,pages*32);
#endif
        if(slot<slots_)memcpy(digest,tables_+slot*16384+(index%512)*32,pages*32);
        IOLockUnlock(cacheLock_);
        __atomic_add_fetch(&hesDemandPages,pages,__ATOMIC_RELAXED);
        __atomic_add_fetch(&hesCachePages,cached+cachedTail,__ATOMIC_RELAXED);
        __atomic_add_fetch(&hesAheadPages,fetch-pages,__ATOMIC_RELAXED);
        unsigned missing=fetch-cached-cachedTail;
        const unsigned char *data=page;
#ifdef HES_UFS_WIDE
        unsigned loan=~0u;
        const unsigned char *dma=nullptr;
        bool failedLoan=false;
        unsigned char *clientPages[capacity_*2];
        unsigned char *client=nullptr;
        IOMemoryMap *clientView=nullptr;
        if(clientPair){
            int rc=hesWideClient(buffer,done,spec_.first+index,pages*2,clientPages,&clientView);
            if(rc<0){quarantined=true;status=kIOReturnIOError;break;}
            if(rc)client=clientPages[0];
            if(rc==2){
                __atomic_add_fetch(&hesDemandPages,pages,__ATOMIC_RELAXED);
                take*=2;pages*=2;fetch=pages;
            }
        }
        // Only fall back to staged reads when no client data was submitted.
        // These buffers can still be released one at a time.
        if(!client && (following<dmaSlots_ || pipeline)){
            if(following<dmaSlots_){
                loan=following;
                following=pipeline?hesWideSubmit(spec_.first+index+pages,limit):dmaSlots_;
            }else loan=hesWidePair(spec_.first+index,pages,&following);
            if(loan<dmaSlots_){
                dma=hesWideWait(loan);
                failedLoan=!dma;
                // A racing cache fill cannot change the range already sent.
                firstHits=cached=cachedTail=0;
                missing=pages;
            }
        }else if(!client && wide && missing){
            if(!skip && take==pages*4096 && missing==pages && fetch==pages &&
               !cached && !cachedTail && pending>=dmaSlots_){
                int rc=hesWideClient(buffer,done,spec_.first+index,pages,clientPages,&clientView);
                if(rc<0){quarantined=true;status=kIOReturnIOError;break;}
                if(rc)client=clientPages[0];
            }
            if(!client)dma=hesWideRead(spec_.first+index+cached,missing,&loan);
        }
        if(pending<dmaSlots_){
            const unsigned char *src=hesWideWait(pending);
            bool valid=src && matchesPage(src,pins+pin*32,16384);
            if(valid){
                memcpy(digest,src+(index%512)*32,pages*32);
                IOLockLock(cacheLock_);
                publish(src);
                IOLockUnlock(cacheLock_);
            }
            if(src)hesWideRelease(pending);
            if(!valid){
                if(dma)hesWideRelease(loan);
                __atomic_store_n(&integrityFailure,tableLba,__ATOMIC_RELAXED);
                status=kIOReturnIOError;
                break;
            }
        }
        bool verified=!failedLoan;
        if(client)data=client;
        else if(dma){
            if(!cached && !cachedTail)data=dma;
            else memcpy(page+cached*4096,dma,missing*4096);
        }else{
            // A saturated pool must not block a reentrant completion.
            for(unsigned i=0;i<missing && verified;i+=legacy){
                unsigned chunk=missing-i>legacy?legacy:missing-i;
                verified=hesReadPages(spec_.first+index+cached+i,page+(cached+i)*4096,chunk);
            }
        }
#else
        bool verified=!missing || hesReadPages(spec_.first+index+cached,page+cached*4096,missing);
#endif
        for(unsigned j=0;verified && j<pages;j++){
            const unsigned char *want=j<capacity_?digest+32*j:page+32*(j-capacity_);
#ifdef HES_UFS_WIDE
            if(client)verified=matchesPage(clientPages[j],want);
            else
#endif
            verified=matchesPage(data+4096*j,want);
        }
        // A full streaming slice already goes directly from the DMA loan
        // to writeBytes. Avoid a second full copy into the prediction cache.
        bool keep=true;
#ifdef HES_UFS_WIDE
        keep=!client && !(pipeline && dma && fetch==pages);
#endif
        if(verified && ahead_ && cached<pages){
            IOLockLock(cacheLock_);
            // Another request may have reused this slot while the disk lock was held.
            Stream &st=streams_[selected];
            if(st.stamp==ticket){
                st.unused=keep?(1u<<fetch)-(1u<<pages):0;
                if(pages>capacity_)st.next=index+pages;
                if(fetch>pages && aheadDebt_<8*limit)aheadDebt_+=fetch-pages;
                st.speculative=0;
                st.start=index;
                st.demanded=pages;
                st.count=keep?fetch:0;
                if(keep)memcpy(ahead_+selected*capacity_*4096,data,fetch*4096);
                else st.stamp=0;
            }
            IOLockUnlock(cacheLock_);
        }
        bool delivered=false;
#ifdef HES_UFS_WIDE
        if(client){
            if(!verified)for(unsigned j=0;j<pages;++j)memset(clientPages[j],0,4096);
            if(clientView)clientView->release();
            delivered=buffer->complete(kIODirectionIn)==kIOReturnSuccess && verified;
        }else
#endif
        delivered=verified && buffer->writeBytes(done,data+skip,take)==take;
#ifdef HES_UFS_WIDE
        if(dma)hesWideRelease(loan);
#endif
        if(!verified){
            __atomic_store_n(&integrityFailure,spec_.first+index,__ATOMIC_RELAXED);
            status=kIOReturnIOError;
            break;
        }
        if(!delivered){
            status=kIOReturnIOError;
            break;
        }
        if(firstHits){
            IOLockLock(cacheLock_);
            backgroundDebt_=firstHits*2>=backgroundDebt_?0:backgroundDebt_-firstHits*2;
            IOLockUnlock(cacheLock_);
            __atomic_add_fetch(hesAheadStats+3,firstHits,__ATOMIC_RELAXED);
        }
        done+=take;
    }
#ifdef HES_UFS_WIDE
    // On verification or delivery failure, retire the outstanding read
    // before the descriptor's completion can reenter the driver.
    if(following<dmaSlots_ && hesWideWait(following))hesWideRelease(following);
#endif
    releaseScratch(page,limit,scratchToken);
#ifdef HES_UFS_WIDE
    if(predict)trackEnd(token,block+nblks,status==kIOReturnSuccess);
    if(quarantined)return kIOReturnSuccess;
#endif
    completion->action(completion->target, completion->parameter, status, done);
    return kIOReturnSuccess;
}

#undef runRead
extern "C" IOService *hes_create_window(const struct HesWindowSpec *spec, IOService *provider)
{
    HesWindow *win = new HesWindow;
    if (!win) {
        return nullptr;
    }
    if (!win->init(nullptr) || !win->configure(spec)) {
        win->release();
        return nullptr;
    }
    if (!win->attach(provider)) {
        win->release();
        return nullptr;
    }
    if (!win->start(provider)) {
        win->detach(provider);
        win->release();
        return nullptr;
    }
    return win;
}

#ifdef HES_DATA_ROOT
extern "C" void ramInit() __asm__("__GLOBAL__sub_I_NativeRamBlock.cpp");
static bool hesPublishData(IOService *provider) {
    auto name=OSSymbol::withCString("NativeRamBlock");
    if(!name)return false;
    auto meta=OSMetaClass::getMetaClassWithName(name);
    name->release();
    if(!meta)return false;
    auto object=meta->alloc();
    auto service=OSDynamicCast(IOService,object);
    if(!service || !service->init(nullptr) || !service->attach(provider)){
        if(object)object->release();
        return false;
    }
    if(service->start(provider))return true;
    service->detach(provider);
    service->release();
    return false;
}
#endif
extern "C" void baseInit() __asm__("__GLOBAL__sub_I_IOBlockStorageDevice.cpp");
extern "C" void windowInit() __asm__("__GLOBAL__sub_I_HesWindow.cpp");
static const OSMetaClass *storageParent;
extern "C" const OSMetaClass *native_source_storage_parent(){return storageParent;}
extern "C" unsigned hesPublish(IOService *provider){
    OSKextLoadKextWithIdentifier("com.apple.iokit.IOStorageFamily");
    auto sym=OSSymbol::withCString("IOBlockStorageDevice");
    if(!sym)return 2;
    storageParent=OSMetaClass::getMetaClassWithName(sym);
    sym->release();
    if(!storageParent)return 3;
    if(storageParent->getClassSize()!=sizeof(IOBlockStorageDevice))return 4;
    void *token=OSMetaClass::preModLoad("com.apple.iokit.IOStorageFamily");
    if(!token)return 5;
    baseInit();
    windowInit();
#ifdef HES_DATA_ROOT
    ramInit();
#endif
    if(OSMetaClass::postModLoad(token)!=kOSReturnSuccess)return 6;
    if(OSKextLoadKextWithIdentifier("com.apple.filesystems.apfs")!=kOSReturnSuccess)return 7;
    // Compressed system binaries need the decoder before root discovery starts.
    if(OSKextLoadKextWithIdentifier("com.apple.AppleFSCompression.AppleFSCompressionTypeZlib")!=kOSReturnSuccess)
        IOLog("HES: filesystem compression decoder unavailable\n");
    const HesWindowSpec windows[]={{"OS",57510656,61049088,61774592},{"SystemOS",61049088,61761280,61802240},{"App",61761280,61774592,61807872}};
    unsigned mask=0x10;
#ifdef HES_DATA_ROOT
    if(hesPublishData(provider))mask|=8;
#endif
    for(unsigned i=0;i<3;i++)if(hes_create_window(&windows[i],provider))mask|=1u<<i;
    return mask;
}

static const char *const volumeIDs[]={"84581E99-85BE-4957-AC53-2947E887B3E4","6678E466-2F88-4C56-9408-DC7361BAA0BA","F2AEA010-C8EB-4AF8-92A9-4B90781CD668"};
static unsigned hesVolumesFor(bool check,dev_t dev){
    IORegistryIterator *it=IORegistryIterator::iterateOver(gIOServicePlane,kIORegistryIterateRecursively);
    if(!it)return ~0u;
    unsigned result=0;

    while(auto entry=it->getNextObject()){
        IOService *media=OSDynamicCast(IOService,entry);
        if(!media || !media->metaCast("IOMedia"))continue;
        auto mj=OSDynamicCast(OSNumber,media->getProperty(kIOBSDMajorKey));
        auto mn=OSDynamicCast(OSNumber,media->getProperty(kIOBSDMinorKey));
        if(!mj || !mn)continue;
        if(check && (mj->unsigned32BitValue()!=unsigned(major(dev)) || mn->unsigned32BitValue()!=unsigned(minor(dev))))continue;
        unsigned first=0,depth=0;
        for(auto svc=media;svc && depth++<64;svc=svc->getProvider()){
            auto win=OSDynamicCast(HesWindow,svc);
            if(win){first=win->startLBA();break;}
        }
        if(!first)continue;
        const unsigned starts[]={57510656,61049088,61761280};
        auto obj=entry->copyProperty("UUID");
        auto str=OSDynamicCast(OSString,obj);
        if(str)for(unsigned i=0;i<3;i++)if(first==starts[i] && str->isEqualTo(volumeIDs[i]))result|=1u<<i;
        if(obj)obj->release();
    }
    if(!it->isValid())result|=0x80000000;
    it->release();
    return result;
}

extern "C" unsigned hesVolumes(){return hesVolumesFor(false,0);}

extern "C" volatile int native_owner_root_accepted;
extern "C" int native_verified_block_root_authorized(dev_t dev){
    if(dev==NODEV || hesIntegrity())return 0;
    unsigned mask=hesVolumesFor(true,dev);
    return mask==1 || (native_owner_root_accepted && (mask==2 || mask==4));
}
extern "C" int native_verified_block_manifest_sha384(dev_t dev,const char *uuid,uint8_t digest[48]){
    if(!uuid || !digest || !native_verified_block_root_authorized(dev))return 0;
    unsigned mask=hesVolumesFor(true,dev);
    for(unsigned i=0;i<3;i++)if(mask==(1u<<i) && !strcmp(uuid,volumeIDs[i])){
        SHA384_CTX hash;
        static const char domain[]="UniXNU.HES.PagePins.v1";
        SHA384_Init(&hash);
        SHA384_Update(&hash,domain,sizeof(domain));
        SHA384_Update(&hash,uuid,36);
        SHA384_Update(&hash,pins,sizeof(pins)-1);
        SHA384_Final(digest,&hash);
        return 1;
    }
    return 0;
}
extern "C" int native_verified_block_volume_device(const char *uuid, dev_t *device, char *path, size_t size)
{
    if (!uuid || !device || !path || size < 6 || strlen(uuid) != 36) return 0;
    *device = NODEV;
    path[0] = 0;

    /* Wait up to 15s for asynchronous AppleAPFSContainerScheme matching to publish IOMedia + BSD name */
    for (unsigned attempt = 0; attempt < 150; ++attempt) {
        OSDictionary *matching = IOService::serviceMatching("IOMedia");
        OSDictionary *properties = OSDictionary::withCapacity(1);
        OSString *wanted = OSString::withCString(uuid);
        if (!matching || !properties || !wanted) {
            OSSafeReleaseNULL(wanted);
            OSSafeReleaseNULL(properties);
            OSSafeReleaseNULL(matching);
            return 0;
        }
        bool ready = properties->setObject("UUID", wanted) && matching->setObject("IOPropertyMatch", properties);
        wanted->release();
        properties->release();
        OSIterator *iterator = ready ? IOService::getMatchingServices(matching) : nullptr;
        matching->release();
        if (!iterator) {
            IOSleep(100);
            continue;
        }
        unsigned matches = 0;
        bool authenticated = false;
        dev_t candidate = NODEV;
        char candidatePath[64] = {};
        while (OSObject *object = iterator->getNextObject()) {
            IOService *media = OSDynamicCast(IOService, object);
            if (!media) continue;
            if (++matches != 1) {
                authenticated = false;
                break;
            }
            OSString *identity = OSDynamicCast(OSString, media->getProperty("UUID"));
            OSString *name = OSDynamicCast(OSString, media->getProperty(kIOBSDNameKey));
            OSNumber *mjr = OSDynamicCast(OSNumber, media->getProperty(kIOBSDMajorKey));
            OSNumber *mnr = OSDynamicCast(OSNumber, media->getProperty(kIOBSDMinorKey));
            if (!identity || strcmp(identity->getCStringNoCopy(), uuid) != 0 || !name || !mjr || !mnr ||
                !name->getLength() || name->getLength() >= sizeof(candidatePath) - 6 || name->getLength() >= size - 6 ||
                mjr->unsigned64BitValue() > 255 || mnr->unsigned64BitValue() > 0xffffff) {
                continue;
            }
            candidate = static_cast<dev_t>(makedev(mjr->unsigned32BitValue(), mnr->unsigned32BitValue()));
            if (!native_verified_block_root_authorized(candidate)) continue;
            snprintf(candidatePath, sizeof(candidatePath), "/dev/%s", name->getCStringNoCopy());
            authenticated = true;
        }
        iterator->release();
        if (authenticated && matches == 1) {
            *device = candidate;
            strlcpy(path, candidatePath, size);
            IOLog("HesWindow: volume_device(%s) -> %s (dev=0x%x) after %u ms\n",
                  uuid, candidatePath, static_cast<unsigned>(candidate), attempt * 100U);
            return 1;
        }
        IOSleep(100);
    }
    IOLog("HesWindow: volume_device(%s) TIMED OUT after 15000 ms\n", uuid);
    return 0;
}

#ifdef HES_DATA_ROOT
#include "store_callbacks.h"
#ifdef HES_DESKTOP
extern "C" {
unsigned hes_store_check=0xff;
void hesStoreLock();
void hesStoreUnlock();
bool hesStoreMedia();
bool hesStoreIssue(const hesstore::Command &,uint32_t,uint8_t *,const uint8_t *,hesstore::Completion &);
extern uint8_t native_ram_block_seed_sha256[32];
}
#ifdef HES_STORE_PROBE
#include "store_probe.h"
extern "C" void hes_record(const char *);
static unsigned probeReady,probeStarted;
#ifdef HES_UFS_WIDE
extern "C" void hesWideAfterProbe();
#endif
extern "C" void hesStoreBind(){
    __atomic_store_n(&probeReady,1u,__ATOMIC_RELEASE);
}
// attachStore asks for the mode after the imported seed has its SHA-256.
// No Store is bound, even for a matching header. The RAM disk stays volatile.
void hesProbeOnce(){
    if(!__atomic_load_n(&probeReady,__ATOMIC_ACQUIRE) ||
       __atomic_exchange_n(&probeStarted,1u,__ATOMIC_ACQ_REL))return;
    static uint8_t header[4096];
    hesstore::Board board{hesStoreLock,hesStoreUnlock,nullptr,hesStoreIssue};
    hesstore::Transport<hesstore::Board> transport(board);
    hesStoreLock();
    const unsigned status=hesStoreMedia() ?
        hesstore::probeHeader(transport,native_ram_block_seed_sha256,header) : hesstore::Unavailable;
    memset(header,0,sizeof header);
    hesStoreUnlock();
    __atomic_store_n(&hes_store_check,status,__ATOMIC_RELEASE);
#ifdef HES_UFS_WIDE
    // The inherited single slot is no longer needed. Only now may MCQ
    // replace it, before hesPublish creates the read-only windows.
    hesWideAfterProbe();
#endif
    char line[64];
    snprintf(line,sizeof line,"MARK STORE RO status=%u",status);
    hes_record(line);
}
#else
namespace hesstore {
static bool verifyHes(uint64_t,uint64_t,uint64_t,uint64_t);
static Store device({hesStoreLock,hesStoreUnlock,verifyHes,hesStoreIssue});
static bool verifyHes(uint64_t lo,uint64_t hi,uint64_t base,uint64_t stop){
    if(lo!=begin || hi!=end || base!=first || stop!=end-reserve || !hesStoreMedia())return false;
    if(device.opened)return true;
    // Never initialize, reset or overwrite a foreign or unallocated tail.
    unsigned nonzero=0;
    for(unsigned i=0;i<32;i++)nonzero|=native_ram_block_seed_sha256[i];
    if(!nonzero){
        __atomic_store_n(&hes_store_check,6u,__ATOMIC_RELEASE);
        return false;
    }
    static uint8_t header[4096];
    unsigned status=device.transport.read(first,1,header) ?
        unsigned(persist::checkHeader(header,pages,native_ram_block_seed_sha256,nullptr)) : 4u;
    __atomic_store_n(&hes_store_check,status,__ATOMIC_RELEASE);
    return status==0;
}
}
extern "C" void hesStoreBind(){
    unsigned mode=0,reset=0;
    if(PE_parse_boot_argn("data-persist",&mode,sizeof(mode)) && mode==2 &&
       !PE_parse_boot_argn("data-reset",&reset,sizeof(reset)))hesstore::activeStore=&hesstore::device;
}
#endif
#endif
#endif
