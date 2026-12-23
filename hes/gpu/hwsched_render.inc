static_assert(NativeAdrenoSubmitMaxBuffers==HesSched::maxIBs,"submit capacity changed");
static HesSched::Render hesRenderer;
static unsigned hesVmChanges;
static unsigned hesGlobalsCount,hesGlobalsSkipped;
extern "C" bool hesGmuMapGlobals(NativeAdrenoVm *vm,uint64_t *handles) {
    auto *kernel=NativeAdrenoGpuContextVm();
    if (!hesSchedPort || !vm || !kernel || gHfi.poisoned || !hesRenderer.job.queue) return false;
    unsigned mapped=0,skipped=0;
    const bool ok=HesSched::mapGlobals(hesSchedPort->globals,*kernel,*vm,handles,mapped,skipped);
    if (!hesGlobalsCount || !ok) {
        char line[80];
        snprintf(line,sizeof line,"MARK GMU globals mapped=%u skipped=%u ok=%u",mapped,skipped,unsigned(ok));
        hes_record(line);
    }
    if (!ok) return false;
    if (!hesGlobalsCount) { hesGlobalsCount=mapped; hesGlobalsSkipped=skipped; }
    return mapped==hesGlobalsCount && skipped==hesGlobalsSkipped;
}
// The boot overlay can run before Metal exists and after the USB reader
// exits. Publish just the first error, never sample live GPU registers there.
static char hesFirstStop[96];
// Boot lifetime, one writer per slot. Never read GPU registers from scanout.
static char hesDetails[6][96];
static unsigned hesDetailState[6];
static void hesSaveDetail(unsigned slot,const char *text) {
    unsigned empty=0;
    if(slot>=6 || !__atomic_compare_exchange_n(&hesDetailState[slot],&empty,1u,false,__ATOMIC_RELAXED,__ATOMIC_RELAXED))return;
    snprintf(hesDetails[slot],96,"%s",text);
    __atomic_store_n(&hesDetailState[slot],2u,__ATOMIC_RELEASE);
}
extern "C" const char *hesGmuDetail(unsigned slot) {
    return slot<6 && __atomic_load_n(&hesDetailState[slot],__ATOMIC_ACQUIRE)==2 ? hesDetails[slot] : nullptr;
}
static unsigned hesStopState;
static char hesFirstSequence[96];
static unsigned hesSequenceState;
extern "C" void hesGmuSaveSequence(const char *line) {
    unsigned empty=0;
    if(!__atomic_compare_exchange_n(&hesSequenceState,&empty,1u,false,__ATOMIC_RELAXED,__ATOMIC_RELAXED))return;
    snprintf(hesFirstSequence,sizeof hesFirstSequence,"%s",line);
    __atomic_store_n(&hesSequenceState,2u,__ATOMIC_RELEASE);
}
extern "C" const char *hesGmuSequence() {
    return __atomic_load_n(&hesSequenceState,__ATOMIC_ACQUIRE)==2 ? hesFirstSequence : nullptr;
}
static unsigned hesLastRetired;
extern "C" unsigned hesGmuRetiredFence() {
    return __atomic_load_n(&hesLastRetired,__ATOMIC_ACQUIRE);
}
static void hesSaveStop(const char *text) {
    unsigned empty=0;
    if (!__atomic_compare_exchange_n(&hesStopState,&empty,1u,false,__ATOMIC_RELAXED,__ATOMIC_RELAXED)) return;
    snprintf(hesFirstStop,sizeof hesFirstStop,"%s",text);
    __atomic_store_n(&hesStopState,2u,__ATOMIC_RELEASE);
}
extern "C" const char *hesGmuStopText() {
    return __atomic_load_n(&hesStopState,__ATOMIC_ACQUIRE)==2 ? hesFirstStop : nullptr;
}
extern "C" void hesGmuVmStop(const char *stage,unsigned rc,unsigned detail) {
    char msg[96];
    snprintf(msg,sizeof msg,"GMU VM %s RC %X DETAIL %X",stage,rc,detail);
    hesSaveStop(msg);
    hes_record(msg);
}
// The poisoned renderer retains both boot-lifetime mappings. Publish once,
// never touch the HFI consumer, resume dispatch or promote a late fence.
static struct {
    volatile const uint32_t *queue,*scratch;
    unsigned state,ts,wr;
} hesLate;
static void hesPublishLate(volatile const uint32_t *q,volatile const uint32_t *s,unsigned ts,unsigned wr) {
    unsigned empty=0;
    if (!q || !s || !__atomic_compare_exchange_n(&hesLate.state,&empty,1u,false,__ATOMIC_RELAXED,__ATOMIC_RELAXED)) return;
    hesLate.queue=q; hesLate.scratch=s; hesLate.ts=ts; hesLate.wr=wr;
    __atomic_store_n(&hesLate.state,2u,__ATOMIC_RELEASE);
}
static unsigned hesCutMask(volatile const uint32_t *s) {
    unsigned mask=0;
    for(unsigned i=0;i<5;++i)if(s[10+i]==i+1)mask|=1u<<i;
    return mask;
}
extern "C" void hesGmuLate(unsigned n) {
    if (__atomic_load_n(&hesLate.state,__ATOMIC_ACQUIRE)!=2) return;
    unsigned rd=hesLate.queue[5],sop=hesLate.scratch[0],eop=hesLate.scratch[2];
    char line[96];
    snprintf(line,sizeof line,"MARK GMU late n=%u ts=%u wr=%u rd=%u sop=%u eop=%u pre=%u post=%u cut=%x",n,hesLate.ts,hesLate.wr,rd,sop,eop,
        unsigned(hesLate.scratch[8]),unsigned(hesLate.scratch[9]),hesCutMask(hesLate.scratch));
    if(n>=16)hesSaveDetail(5,line);
    hes_record(line);
}
static void hesGmuBootStop(unsigned step,unsigned rc) {
    char msg[96];
    snprintf(msg,sizeof msg,"GMU BOOT STEP %u RC %X",step,rc);
    hesSaveStop(msg);
    hes_record(msg);
}
// Only after the sole submission path has stopped. No kicks or fault clears.
static void hesTimeoutPipes(uint64_t scratch=0,uint64_t draw=0) {
    uint32_t power=~0u;
    if (gM6.step!=9 || !gM6.oob_ok || !hesSchedPort || hesSchedPort->fault() ||
        grd(nullptr,IGM_WIN_GMU,IGM_GMU(IGM_PWR_CLK_STATUS),&power) || (power&3)) {
        hesSaveDetail(4,"PIPE SKIPPED"); hes_record("MARK GMU pipe skipped");
        return;
    }
    char line[96];
    const unsigned before=gM7.io_errors;
    const auto busy=gpuRd(A840_RBBM_STATUS), irq=gpuRd(A840_RBBM_INT_0_STATUS);
    const auto saved=gpuRd(A840_CP_APERTURE_CNTL_HOST);
    if (gM7.io_errors!=before || saved) {
        hesSaveDetail(4,"PIPE UNAVAILABLE"); hes_record("MARK GMU pipe unavailable");
        return;
    }
    snprintf(line,sizeof line,"MARK GMU gx busy=%x irq=%x",busy,irq);
    hes_record(line);
    for(unsigned pipe=A840_PIPE_BR;pipe<=A840_PIPE_BV;++pipe) {
        aperture(pipe);
        // gen8_reg.h: remaining/initial dwords, never expose GPU addresses.
        const auto hi=gpuRd(0x901),lo=gpuRd(0x900),again=gpuRd(0x901);
        const auto state=gpuRd(0x8b9);
        const auto rem=gpuRd(0x902), initial=gpuRd(0x903), inner=gpuRd(0x906);
        const auto sqe=gpuRd(A840_CP_SQE_STATUS_PIPE), hw=gpuRd(A840_CP_HW_FAULT_STATUS_PIPE);
        const auto lo2=gpuRd(0x900),hi2=gpuRd(0x901);
        aperture(A840_PIPE_NONE);
        if (gM7.io_errors!=before) {
            hesSaveDetail(4,"PIPE READ ERROR"); hes_record("MARK GMU pipe read error");
            return;
        }
        snprintf(line,sizeof line,"MARK GMU pipe=%u left=%x init=%x inner=%x sqe=%x hw=%x",
            pipe,rem,initial,inner,sqe,hw);
        hes_record(line);
        // Report exact matches only. A fetched IB need not have executed.
        const uint64_t base=(uint64_t(hi)<<32)|lo;
        const bool stable=hi==again && hi==hi2 && lo==lo2;
        const char *part=!stable?"moving":!scratch || !draw?"untracked":
            draw==scratch+128 || draw==scratch+192?"ambiguous":
            base==scratch+128?"pre":base==scratch+192?"post":base==draw?"draw":"unknown";
        snprintf(line,sizeof line,"MARK GMU fetch pipe=%u part=%s state=%x",pipe,part,state);
        hesSaveDetail(pipe==A840_PIPE_BR?2:3,line);
        hes_record(line);
    }
    // Match gen8_gmu.c after restoring the host aperture.
    const auto bridge=gpuRd(0x822),context=gpuRd(0x8c0);
    if(gM7.io_errors==before) {
        snprintf(line,sizeof line,"MARK GMU bridge=%x context=%x",bridge,context);
        hesSaveDetail(4,line);
        hes_record(line);
    } else hesSaveDetail(4,"BRIDGE READ ERROR");
}
static bool hesGmuResult(HesSched::Result rc,uint64_t draw=0) {
    if (rc==HesSched::Ack) return true;
    gHfi.poisoned=1;
    const auto &r=hesRenderer;
    char line[96];
    snprintf(line,sizeof line,"MARK GMU stop stage=%u rc=%u rx=%x st=%x wr=%u fsr=%x sop=%u",
        r.stage,unsigned(rc),r.events.rx,r.events.status,r.cursor,smmuRd(bank0()+0x58),
        r.job.scratch && r.stage==10 ? unsigned(r.job.scratch[0]) : 0u);
    hes_record(line);
    if ((r.events.rx&255)==150) {
        const auto &e=r.events;
        const unsigned fsr=smmuRd(bank0()+0x58);
        unsigned region=0;
        if (!hesContextClean(fsr)) {
            const unsigned lo=smmuRd(bank0()+0x60), hi=smmuRd(bank0()+0x64);
            region=hi ? 1 : (lo>=0x80000000 && lo<0x84000000) ? 32+((lo-0x80000000)>>21) :
                (lo>>12)==0x50000 ? 2 : (lo>>12)==0x302 ? 3 : 4;
        }
        snprintf(line,sizeof line,"MARK GMU bad code=%u ctx=%u ts=%u reg=%u val=%x fsr=%x zone=%u",
            e.badCode,e.badContext,e.badTs,e.badKey,e.badValue,fsr,region);
        hes_record(line);
        snprintf(line,sizeof line,"GMU BAD %u K %u V %X F %X Z %u RD %u E %u MAP %u SKIP %u",
            e.badCode,e.badKey,e.badValue,fsr,region,e.consumed,e.eop,hesGlobalsCount,hesGlobalsSkipped);
    } else if (r.stage>=3 && r.stage<=6)
        snprintf(line,sizeof line,"GMU S %u RC %u TX %X RX %X DATA %X ST %X",r.stage,unsigned(rc),
            r.events.tx,r.events.rx,r.events.data,r.events.status);
    else
        snprintf(line,sizeof line,"GMU S %u RC %u TS %u RET %u EOP %u RD %u WR %u RX %X",
            r.stage,unsigned(rc),r.ts,r.events.retired,r.events.eop,r.events.consumed,r.cursor,r.events.rx);
    hesSaveStop(line);
    if (rc==HesSched::Timeout && r.stage==10) {
        hesTimeoutPipes(draw?r.job.scratchVA:0,draw);
        hesPublishLate(r.job.queue,r.job.scratch,r.ts,r.cursor);
        hesGmuLate(0);
    }
    return false;
}
static bool hesDrawTrace;
extern "C" bool hesGmuDrawTrace() { return hesDrawTrace; }
static bool hesGmuAdopt() {
    unsigned trace=0;
    hesDrawTrace=PE_parse_boot_argn("hes-draw-trace",&trace,sizeof trace) && trace==1;
    auto &p=*hesSchedPort;
    uint64_t table=0;
    auto *ctx=NativeAdrenoGpuContextObject();
    if (!ctx || ctx->readTtbr0(&table) || (table>>48)!=kGpuAsid) return hesGmuResult(HesSched::Fault);
    HesSched::Job job={reinterpret_cast<volatile uint32_t *>(p.queueView.va),gGpuCpu[4],
        hesQueueVA,uint32_t(gM8.buf[4].iova),hesQueueVA+4096,table};
    if (!hesGmuResult(hesRenderer.adopt(gHfi,p,job,hesSchedReport,
            reinterpret_cast<volatile uint32_t *>(p.indirectView.va)))) return false;
    __atomic_store_n(&hesSchedDone,0u,__ATOMIC_RELEASE);
    hes_record("MARK GMU render adopted");
    return true;
}
extern "C" bool hesGmuSwitch(uint64_t table) {
    if (!hesSchedPort || gHfi.poisoned) return false;
    auto rc=hesRenderer.switchTo(gHfi,*hesSchedPort,table);
    if (++hesVmChanges<=12 || rc!=HesSched::Ack) {
        char line[80];
        snprintf(line,sizeof line,"MARK GMU vm n=%u asid=%u rc=%u",hesVmChanges,unsigned(table>>48),unsigned(rc));
        hes_record(line);
    }
    return hesGmuResult(rc);
}
// One producer under the native submit lock. Consume the plan once, on exact match.
static unsigned hesCuts[5],hesCutKey[4],hesPlanWhy=9;
extern "C" void hesGmuPlan(const uint32_t *words,const unsigned *cuts,unsigned why) {
    hesPlanWhy=why;
    for(unsigned i=0;i<5;++i)hesCuts[i]=cuts[i];
    for(unsigned i=0;i<4;++i)hesCutKey[i]=words[i];
}
extern "C" bool hesGmuSubmit(const uint32_t *words,unsigned count,unsigned number,bool reset) {
    uint32_t header=0;
    if (!hesSchedPort || gHfi.poisoned || AdrenoPM4Type7(0x3f,3,&header)!=AdrenoPM4Success) return false;
    auto &r=hesRenderer;
    const unsigned trace=(hesDrawTrace && count==4 && (number==3 || number==4))?number:0;
    const uint64_t draw=trace?(uint64_t(words[2])<<32)|words[1]:0;
    bool split=trace==4 && hesCutKey[0]!=0;
    for(unsigned i=0;split && i<4;++i)split=words[i]==hesCutKey[i];
    const unsigned why=trace==4?(hesPlanWhy?hesPlanWhy:split?0u:10u):0u;
    split=split && !why;
    hesPlanWhy=9;
    hesCutKey[0]=0;
    auto rc=r.submit(gHfi,*hesSchedPort,words,count,header,reset,trace,split?hesCuts:nullptr);
    if(trace && r.stage==10) {
        char mark[96];
        snprintf(mark,sizeof mark,"MARK GMU edge f=%u pre=%u post=%u wr=%u cut=%x why=%x dw=%u",
            number,unsigned(r.job.scratch[8]),unsigned(r.job.scratch[9]),r.cursor,hesCutMask(r.job.scratch),why,words[3]);
        hesSaveDetail(number-3,mark);
        hes_record(mark);
    }
    if (rc==HesSched::Ack) __atomic_store_n(&hesLastRetired,number,__ATOMIC_RELEASE);
    if (number<=32 || !(number&255) || rc!=HesSched::Ack) {
        char line[96];
        snprintf(line,sizeof line,"MARK GMU job f=%u ib=%u ts=%u rd=%u eop=%u ret=%u rc=%u",
            number,count/4,r.ts,r.events.consumed,r.events.eop,r.events.retired,unsigned(rc));
        hes_record(line);
    }
    return hesGmuResult(rc,draw);
}
