// Only complete, pinned pages verified against a kernel VA are eligible.
extern "C" uintptr_t hesClientPhys(uintptr_t) __asm__("_ml_vtophys");
#ifdef HES_UFS_S1
extern "C" int hesClientManaged(unsigned) __asm__("_pmap_valid_page");
extern "C" unsigned hesClientCache(unsigned) __asm__("_pmap_cache_attributes");
extern "C" uintptr_t hesClientAlias(uint64_t) __asm__("_phystokv");
extern "C" uintptr_t hesClientWritable(uintptr_t) __asm__("_mmu_kvtop_wpreflight");
#endif
static unsigned hesClientStats[7]{},hesClientKinds[7]{},hesScatterPages;
#ifdef HES_UFS_S1
static unsigned hesUfsViews[7]{};
#endif
extern "C" unsigned hesReadClasses[3];
static void hesClientSync(unsigned char *const *addresses,unsigned pages){
    for(unsigned n=0;n<pages;++n){
        const auto address=reinterpret_cast<uintptr_t>(addresses[n]);
        for(unsigned i=0;i<4096;i+=diskIO.stride){
            auto line=address+i;
            __asm__ volatile("dc civac, %0"::"r"(line):"memory");
        }
    }
    __asm__ volatile("dsb sy" ::: "memory");
}
// result has one entry per page. Only entries for completed slices are
// valid and only until complete(). No returned alias is cached between I/Os.
// Zero falls back before DMA. A negative result quarantines the request.
extern "C" int hesWideClient(IOMemoryDescriptor *buffer,uint64_t offset,
                             unsigned lba,unsigned pages,unsigned char **result,IOMemoryMap **outMap){
    auto count=[](unsigned i){__atomic_add_fetch(hesClientStats+i,1u,__ATOMIC_RELAXED);};
    count(0);
    *result=nullptr;*outMap=nullptr;
    auto kind=[](unsigned i,unsigned n=1){__atomic_add_fetch(hesClientKinds+i,n,__ATOMIC_RELAXED);};
    auto *direct=OSDynamicCast(IOBufferMemoryDescriptor,buffer);
    auto *b=buffer;
    kind(direct?0:1);
    constexpr unsigned width=hesufs::CanoePool::width;
    const bool pair=pages==width*2;
    const unsigned slice=pair?width:pages;
    const unsigned bytes=pages*4096;
    if(!b || !pages || slice>width ||
       offset>b->getLength() || bytes>b->getLength()-offset){kind(2);count(1);return 0;}
    if(b->getDirection()!=kIODirectionIn){kind(3);count(1);return 0;}
#ifdef HES_UFS_S1
    if((!direct || pair) && (!hesGenericDMA || !hesUfsDomain.attached())){count(1);return 0;}
    if(pair && !hesufs::CanoePool::sameGroup(lba,pages))return 0;
#else
    if(!direct || pair){count(1);return 0;}
#endif
#if defined(HES_UFS_S1) && defined(HES_QUIET_BOOT)
    const auto started=hesDeviceClock();
#endif
    if(b->prepare(kIODirectionIn)!=kIOReturnSuccess){kind(4);count(1);return 0;}
    IOMemoryMap *view=nullptr;
    auto fallback=[&](unsigned i){
        *result=nullptr;
        if(view)view->release();
        count(i);b->complete(kIODirectionIn);return 0;
    };
#ifdef HES_UFS_S1
    // Active domains validate the same control state under their map lock.
    if(!hesBatchMode || (!hesUfsDomain.attached() && !hesUfsDomain.held(true)))return fallback(3);
#else
    if(!hesBatchMode || diskIO.load(hesBatchMode)!=0x0a9f00e0)return fallback(3);
#endif
    hesufs::CanoePool::Scatter sg{},second{};
    for(unsigned i=0;i<bytes;){
        IOByteCount span=0;
        uint64_t page=b->getPhysicalSegment(offset+i,&span,kIOMemoryMapperNone);
        if(span<4096)return fallback(3);
        // One descriptor query per physical run, even across two IOVAs.
        const unsigned end=i+(span>=bytes-i?bytes-i:(unsigned(span)&~4095u));
        for(;i<end;i+=4096,page+=4096){
            if(i<slice*4096){
                if(!sg.append(page,diskBase))return fallback(3);
            }else{
                for(unsigned j=0;j<sg.count;++j)if(sg.pa[j]==page)return fallback(3);
                if(!second.append(page,diskBase))return fallback(3);
            }
        }
    }
    auto physical=[&](unsigned i){return i<slice?sg.pa[i]:second.pa[i-slice];};
    uintptr_t va=0;
    if(direct)va=reinterpret_cast<uintptr_t>(direct->getBytesNoCopy(offset,bytes));
#ifdef HES_UFS_S1
    auto recordView=[](unsigned i,unsigned n=1){__atomic_add_fetch(hesUfsViews+i,n,__ATOMIC_RELAXED);};
    if(!direct){
        // Like arm64 bcopy_phys, use the existing aperture only for managed,
        // default-cache pages with a writable translation. Test the page
        // number BEFORE phystokv (which panics on addresses outside RAM).
        // No copying, mapping allocation, or address arithmetic across pages.
        unsigned miss=0;
        for(unsigned i=0;i<pages;++i){
            const uint64_t pa=physical(i);
            const unsigned pn=unsigned(pa>>12);
            if(!hesClientManaged(pn)){miss=4;break;}
            if(hesClientCache(pn)!=2u){miss=5;break;} // VM_WIMG_DEFAULT
            const uintptr_t alias=hesClientAlias(pa);
            if((alias>>48)!=0xffff || (alias&4095) || hesClientWritable(alias)!=pa){
                miss=6;break;
            }
            result[i]=reinterpret_cast<unsigned char *>(alias);
        }
        if(miss){
            recordView(miss);
            view=b->createMappingInTask(kernel_task,0,kIOMapAnywhere,offset,bytes);
            if(!view || view->getLength()<bytes){kind(5);return fallback(2);}
            va=view->getVirtualAddress();
        }
    }
#endif
    if(direct || view){
        if((va>>48)!=0xffff || (va&4095) || va>~uintptr_t(0)-bytes)return fallback(2);
        for(unsigned i=0;i<pages;++i){
            if(hesClientPhys(va+i*4096)!=physical(i))return fallback(3);
            result[i]=reinterpret_cast<unsigned char *>(va+i*4096);
        }
    }
    bool fragmented=!sg.contiguous() || (pair && !second.contiguous());
    uint64_t bus=sg.pa[0];
    bool usePrds=fragmented;
    auto quarantine=[&](){
        // Keep the prepared descriptor pinned. No completion or page reuse
        // is allowed when the controller may still own either address range.
        *result=nullptr;
        if(view)view->release();
        b->retain();count(6);return -1;
    };
#ifdef HES_UFS_S1
    hesufs::CanoeS1::Mapping mapping{},next{};
    if(hesUfsDomain.attached()){
#ifdef HES_QUIET_BOOT
        hesUfsDomain.charge(0,started,hesDeviceClock());
#endif
        auto rc=hesUfsDomain.map(sg,mapping,pair?&second:nullptr,pair?&next:nullptr);
        if(rc==hesufs::CanoeIova::Unavailable)return fallback(3);
        if(rc!=hesufs::CanoeIova::Mapped)return quarantine();
        bus=mapping.lease.bus;usePrds=false;
    }else if(pair || !direct || !hesUfsDomain.held(true))return fallback(3);
#endif
    if(usePrds && !canoeIO.engine.scatterReady(sg,pages,diskBase))return fallback(3);
    hesClientSync(result,pages);
    uint64_t nextBus=0;
#ifdef HES_UFS_S1
    if(pair)nextBus=next.lease.bus;
#endif
    // Never publish only the first PRD of a mapped pair.
    unsigned id=pair && !nextBus?hesufs::CanoePool::slots:
        hesQueueRead(lba,slice,false,nullptr,bus,usePrds?&sg:nullptr,nextBus);
    bool queued=id!=hesufs::CanoePool::slots;
    bool ok=!queued || hesWaitSlot(id,true);
#ifdef HES_UFS_S1
    // One confirmed CQE covers both IOVAs. Keep both pinned on uncertainty.
    if(mapping.lease.bus && !hesUfsDomain.release(mapping,ok,next.lease.bus?&next:nullptr))ok=false;
#endif
    if(!ok)return quarantine();
    if(!queued)return fallback(4);
    hesClientSync(result,pages);
    hesWideRelease(id);
    *outMap=view; // Caller holds the VA through integrity verification.
#ifdef HES_UFS_S1
    if(!direct){
        kind(6,pages);
        recordView(view?1:0,pages);
        recordView(view?3:2);
    }
#endif
    if(fragmented)__atomic_add_fetch(&hesScatterPages,pages,__ATOMIC_RELAXED);
    __atomic_add_fetch(hesClientStats+5,pages,__ATOMIC_RELAXED);
    return pair?2:1;
}
