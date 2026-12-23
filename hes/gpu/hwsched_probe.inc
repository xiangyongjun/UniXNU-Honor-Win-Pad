// Exclusive cold boot. No AP ring. Only a verified job can hand off to the render path.
extern "C" NativeAdrenoVm *hesGmuVm();
constexpr unsigned hesQueueVA=HesSched::queueVA;
struct HesSchedBlock {
    NativeAdrenoMemory memory;
    uint64_t gmuHandle, gpuHandle, gpuVA;
    unsigned gmuVA, flags, kind, id, bytes, align;
    bool used;
    bool prepare(unsigned n) {
        if (memory.allocate(n,gM5.ctx.output_bits,true,n) || memory.declareSynchronized()) return false;
        memory.declareShared();
        return true;
    }
    static unsigned access(unsigned attr) {
        return 1u | ((attr&1) ? 8u : 0u) | (attr&2);
    }
    bool reserve(unsigned n, unsigned va, unsigned attr) {
        gmuVA=va;
        return prepare(n) && !hesGmuVm()->map(&memory,0,va,access(attr),0,2,&gmuHandle);
    }
};
struct HesSchedPort {
    // Uncached GMU pages by permission class, all mapped while CM3 is
    // halted. Keep each allocation separate for GPU permission checks.
    HesSchedBlock queues, shared[4][11], graphics[32];
    unsigned allocations, graphicsBytes;
    Window queueView;
#ifdef HES_HWSCHED_RENDER
    HesSchedBlock *globals[HesSched::globalSlots]{};
    Window indirectView;
    HesSchedBlock indirect;
    bool valid(uint64_t table) {
        uint64_t seen=0;
        auto *ctx=NativeAdrenoGpuContextObject();
        return ctx && !ctx->readTtbr0(&seen) && seen==table && bank0() &&
            hesContextClean(smmuRd(bank0()+0x58)) && !smmuRd(0x48) && HesSecure::bound();
    }
    bool change(uint64_t table) {
        auto *ctx=NativeAdrenoGpuContextObject();
        return ctx && !ctx->writeTtbr0(table);
    }
#endif
    bool prepare() {
        if (!hesGmuVm() || !queues.reserve(HesSched::sharedBytes,hesQueueVA,3)) return false;
        if (queues.memory.spanCount()!=1) return false;
        queueView={queues.memory.spans()[0].physical,HesSched::sharedBytes,nullptr,0};
        if (!mapOne(queueView,kIOMapWriteCombineCache)) return false;
#ifdef HES_HWSCHED_RENDER
        if (!indirect.reserve(4096,HesSched::indirectVA,3) || indirect.memory.spanCount()!=1) return false;
        indirectView={indirect.memory.spans()[0].physical,4096,nullptr,0};
        if (!mapOne(indirectView,kIOMapWriteCombineCache)) return false;
#endif
        if (!HesSched::prepareVrb(reinterpret_cast<volatile uint32_t *>(queueView.va),
                                  HesSched::sharedBytes)) return false;
        for (unsigned attr=0;attr<4;++attr) {
            unsigned base=0x62000000+attr*0x400000;
            for (unsigned i=0;i<11;++i) {
                unsigned n=i<8 ? 0x10000 : i<10 ? 0x40000 : 0x200000;
                unsigned va=i<8 ? base+i*n : i<10 ? base+0x80000+(i-8)*n : base+0x200000;
                if (!shared[attr][i].reserve(n,va,attr)) return false;
            }
        }
        return true;
    }
    bool bindSecure(const HesSched::Report &r, uint64_t &gpu) {
#ifdef HES_SECURE_CSW
        if (gM6.step!=4 || !HesSched::secureRequest(r)) return false;
        HesSecure::Request request{0,r.flags,r.kind,0,r.handle,0,r.bytes,r.align};
        int rc=HesSecure::FairladyGpuSecureAllocate(&request);
        char line[64];
        snprintf(line,sizeof line,"MARK CSW bind rc=%d count=%u",rc,HesSecure::FairladyGpuSecureBindings());
        hes_record(line);
        if (rc || request.hostHandle!=r.handle || request.gmuAddress) return false;
        gpu=request.gpuAddress;
        return gpu==HesSched::trustedBase;
#else
        (void)r; (void)gpu;
        return false;
#endif
    }
    bool allocate(const HesSched::Report &r, uint64_t &gpu, uint32_t &gmu) {
        if (r.kind==5 || (r.flags&0x1000)) return false;
        if (gM6.step!=4 || !NativeAdrenoGpuContextVm()) return false;
        unsigned unit=1u<<(r.align>>8);
        if (unit<4096) unit=4096;
        unsigned span=(r.bytes+unit-1)&~(unit-1), align=(1u<<(r.align&255))-1;
        HesSchedBlock *slot=nullptr;
        for (auto &group:shared) for (auto &b:group)
            if (b.used && b.id==r.handle && b.kind==r.kind) slot=&b;
        for (auto &b:graphics)
            if (b.used && b.id==r.handle && b.kind==r.kind) slot=&b;
        if (slot) {
            if (slot->flags!=r.flags || slot->bytes!=r.bytes || slot->align!=r.align) return false;
            gpu=slot->gpuVA; gmu=slot->gmuVA;
            return true;
        }
        if (allocations>=32) return false;
        if (r.flags&8) {
            for (auto &b:shared[(r.flags>>4)&3]) {
                if (!b.used && b.memory.bytes()>=span && !(b.gmuVA&align)) { slot=&b; break; }
            }
            if (!slot) return false;
        } else {
            if (span>0x1000000-graphicsBytes) return false;
            slot=&graphics[allocations];
            if (!slot->prepare(span)) return false;
            graphicsBytes+=span;
        }
        if (r.flags&1) {
            // GPU has no running CP yet. Do not modify the running GMU VM.
            gpu=0x80000000+allocations*0x200000;
            if (NativeAdrenoGpuContextVm()->map(&slot->memory,0,gpu,
                    HesSchedBlock::access(r.flags>>1),0,2,&slot->gpuHandle)) return false;
#ifdef HES_HWSCHED_RENDER
            static_assert(HesSched::globalSlots==32 && HesSched::globalBase==0x80000000 &&
                          HesSched::globalStride==0x200000);
            globals[allocations]=slot;
#endif
        }
        gmu=slot->gmuVA;
        slot->gpuVA=gpu; slot->flags=r.flags; slot->kind=r.kind; slot->id=r.handle;
        slot->bytes=r.bytes; slot->align=r.align; slot->used=true;
        ++allocations;
        return true;
    }
    unsigned version() const { return gM5.gmu.hfi_version; }
    bool fault() {
        uint32_t ao=0, intr=0, fw=0;
        return grd(nullptr, IGM_WIN_GMU, IGM_GMU(IGM_AO_HOST_INTERRUPT_STATUS), &ao) ||
               grd(nullptr, IGM_WIN_GMU, IGM_GMU(IGM_GMU2HOST_INTR_INFO), &intr) ||
               grd(nullptr, IGM_WIN_GMU, IGM_GMU(IGM_CM3_FW_INIT_RESULT), &fw) ||
               (ao & IGM_GMU_AO_FATAL) || (intr & IGM_CM3_FAULT) || (fw&0xe00u);
    }
    void delay() { IODelay(100); }
    bool clear() { return !gwr(nullptr, IGM_WIN_GMU, IGM_GMU(IGM_GMU2HOST_INTR_CLR), 1); }
    bool dispatch(unsigned mask) { return !gwr(nullptr,IGM_WIN_GMU,IGM_GMU(IGM_HOST2GMU_INTR_SET),mask); }
    bool idle() {
        for (unsigned t=0;t<2000;++t) {
            uint32_t busy=0;
            if (fault() || grd(nullptr,IGM_WIN_GMU,IGM_GMU(IGM_CX_BUSY_STATUS),&busy)) return false;
            if (!(busy&(1u<<23))) return true;
            delay();
        }
        return false;
    }
};
static HesSchedPort *hesSchedPort;
static HesSched::Report hesSchedReport;
static HesSched::Result hesSchedRc=HesSched::Transport;
static unsigned hesSchedDone;
#ifdef HES_HWSCHED_BURST
static HesSched::Burst hesBurst;
#endif
bool hesSchedPrepare() {
    native_adreno_vm_now_us=vmClockNow;
    if (hesSchedPort || !cpPrepare(true)) return false;
    hesSchedPort=new HesSchedPort{};
    if (!hesSchedPort || !hesSchedPort->prepare()) return false;
#ifdef HES_SECURE_CSW
    for (const auto &b:gM8.buf) {
        if (b.bytes && (b.iova+b.bytes<=b.iova ||
            (b.iova<HesSched::trustedBase+HesSched::trustedBytes &&
             b.iova+b.bytes>HesSched::trustedBase))) return false;
    }
    HesSecure::FairladyGmuMemoryReport memory{};
    for (const auto &p:gM5.payloads) memory.ranges[memory.count++]={p.physical,p.bytes};
    const uint64_t roots[]={gM5.ctx.image.ttbr0,gM8.ctx.image.ttbr0};
    for (auto root:roots)
        memory.ranges[memory.count++]={root&0xfffffffff000ull,4096};
    static HesSecure::FairladyGpuSecureReport report{};
    auto rc=HesSecure::FairladyGpuSecurePrepare(memory,&report);
    char line[96];
    snprintf(line,sizeof line,"MARK CSW phase=%u err=%u tables=%u pages=%u domain=%u probe=%u q=%u",
        report.phase,report.result,report.sharedPages,report.probe.tested,report.domain.result,
        report.probe.result,report.quarantined);
    hes_record(line);
    if (rc || !HesSecure::FairladyGpuSecureReady()) return false;
#endif
    return true;
}
bool hesSchedStart() {
    char line[96];
    snprintf(line,sizeof line,"MARK HWS FW core=%x hfi=%x",gM5.gmu.version,gM5.gmu.hfi_version);
    hes_record(line);
    hesSchedRc=HesSched::probe(gHfi,*hesSchedPort,hesSchedReport);
    return hesSchedRc==HesSched::Ack;
}
static HesSched::Result hesSchedRun(HesSchedPort &port,HesSched::Report &r) {
    using namespace HesSched;
    r.step=6;
    if (gM6.step!=9 || port.fault()) return Fault;
#ifdef HES_SECURE_CSW
    if (!HesSecure::bound()) { hes_record("MARK CSW binding missing"); return Fault; }
    mode7(true);
#else
    mode7();
#endif
#ifdef HES_SECURE_CSW
    if (gpuRd(A840_RBBM_SECVID_TSB_CNTL) ||
        gpuRd(A840_RBBM_SECVID_TSB_TRUSTED_BASE)!=uint32_t(trustedBase) ||
        gpuRd(A840_RBBM_SECVID_TSB_TRUSTED_BASE+1)!=uint32_t(trustedBase>>32) ||
        gpuRd(A840_RBBM_SECVID_TSB_TRUSTED_SIZE)!=trustedBytes ||
        !HesSecure::bound()) {
        hes_record("MARK CSW trusted window failed");
        return Fault;
    }
    hes_record("MARK CSW trusted window verified");
#endif
    if (!gM7.ran || gM7.io_errors || !gM7.checked || gM7.matched!=gM7.checked ||
        (gM7.slices&255)!=7) return Fault;
    const auto &p=gM8.buf;
    gpuWr64(A840_CP_SQE_INSTR_BASE,p[0].iova);
    gpuWr64(A840_CP_AQE_INSTR_BASE_0,p[11].iova);
    if (gM7.io_errors) return Fault;
    r.step=7;
    uint32_t init[]={0,1u<<27,0,0x14b,3,0x20000000,2,uint32_t(p[3].iova),uint32_t(p[3].iova>>32),1u<<31};
    if (AdrenoPM4Type7(0x17,1,init)!=AdrenoPM4Success ||
        AdrenoPM4Type7(0x48,7,init+2)!=AdrenoPM4Success) return Invalid;
    auto rc=command(gHfi,port,r,131,init,10);
    if (rc!=Ack) return rc;
    if (!port.idle()) return Timeout;
    r.step=8;
    if (!zapLoad()) return Rejected;
    uint32_t mode[2]={};
    if (AdrenoPM4Type7(kPm4SetSecureMode,1,mode)!=AdrenoPM4Success) return Invalid;
    rc=command(gHfi,port,r,131,mode,2);
    if (rc!=Ack) return rc;
    if (!port.idle()) return Timeout;
    pipeWr(A840_PIPE_BR,A840_RB_GC_GMEM_PROTECT,A840_GMEM_PROTECT);
    aperture(A840_PIPE_NONE);
    uint64_t ttbr=0;
    auto *ctx=NativeAdrenoGpuContextObject();
    if (gM7.io_errors || !ctx || ctx->readTtbr0(&ttbr) || (ttbr>>48)!=kGpuAsid ||
        p[4].bytes<4096 || p[4].iova>0xfffff000u) return Invalid;
    Job job={reinterpret_cast<volatile uint32_t *>(port.queueView.va),
             gGpuCpu[4],hesQueueVA,uint32_t(p[4].iova),hesQueueVA+4096,ttbr};
    rc=testJob(gHfi,port,r,job);
    if (rc!=Ack) return rc;
#ifdef HES_HWSCHED_BURST
    if (!port.idle() || !HesSecure::bound()) return Fault;
    rc=continueJobs(gHfi,port,r,job,hesBurst);
    if (rc!=Ack) return rc;
#endif
    if (!port.idle() || !bank0() || !hesContextClean(smmuRd(bank0()+0x58)) || smmuRd(0x48)) return Fault;
#ifdef HES_SECURE_CSW
    if (!HesSecure::bound()) { hes_record("MARK CSW domain lost"); return Fault; }
#endif
#ifdef HES_HWSCHED_BURST
    return checkEvents(gHfi,r,burstCount);
#else
    return checkEvents(gHfi,r);
#endif
}
static void hesSchedFinish() {
    auto &r=hesSchedReport;
    auto rc=hesSchedRc;
    if (rc==HesSched::Ack) rc=hesSchedRun(*hesSchedPort,r);
#ifdef HES_HWSCHED_RENDER
    if (rc!=HesSched::Ack) gHfi.poisoned=1;
#else
    gHfi.poisoned=1;
#endif
    char line[96];
#ifdef HES_HWSCHED_BURST
    snprintf(line,sizeof line,"MARK HWS BURST n=%u sent=%u ok=%u bad=%u wr=%u",
        HesSched::burstCount,hesBurst.posted,hesBurst.verified,hesBurst.firstBad,hesBurst.wr);
    hes_record(line);
#endif
    snprintf(line,sizeof line,"MARK HWS step=%u ack=%u rc=%u tx=%x rx=%x data=%x st=%x",
        r.step,r.acks,unsigned(rc),r.tx,r.rx,r.data,r.status);
    hes_record(line);
    snprintf(line,sizeof line,"MARK HWS MEM n=%u kind=%u flags=%x bytes=%u align=%x",
        r.services,r.kind,r.flags,r.bytes,r.align);
    hes_record(line);
    snprintf(line,sizeof line,"MARK HWS JOB rd=%u eop=%u result=%x power=%u retire=%u",r.consumed,r.eop,r.scratch,gM6.step,r.retired);
    hes_record(line);
    __atomic_store_n(&hesSchedDone,unsigned(rc)+1,__ATOMIC_RELEASE);
    // As in igm_cold_start, halt failed startup before GX. After the power
    // vote never reset a potentially active GPU or recycle any backing.
    if (gM6.step<6 && rc!=HesSched::Ack) {
        gwr(nullptr,IGM_WIN_GMU,IGM_GMU(IGM_CM3_SYSRESET),1);
        barrier(nullptr);
    }
}
