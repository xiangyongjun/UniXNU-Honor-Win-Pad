// SPDX-License-Identifier: BSD-2-Clause-Patent
// HES port of iceland/package/IcelandDpuDirect.cpp. One permanent boot display.
// Ported cleanly from mzakamin-hub/UniXNU-iceland (bsd/dev/hakios_iceland_dpu.c) for IOKit linking.
#include <IOKit/IOBufferMemoryDescriptor.h>
#include <IOKit/IODeviceMemory.h>
#include <IOKit/IOLib.h>
#include <kern/task.h>
#include <pexpert/pexpert.h>
#include <stdint.h>
#include <string.h>

#include "HesDpuPolicy.h"
extern "C" void hes_record(const char *);
extern "C" uintptr_t hes_panic_bgra;
extern "C" bool native_adreno_both_rings_fences(unsigned*,unsigned*,unsigned*,unsigned*);
namespace {
using namespace hesdpu;
constexpr uint64_t kMdssPa=0x9800000;
constexpr uint32_t kMdssSize=0x1c9000;
constexpr uint64_t kSmmuPa     = 0x15000000ULL;
constexpr uint32_t kDisplaySid = 0x800u;
constexpr uint32_t kFsrFault   = 0x1feu | (1u << 30) | (1u << 31);
constexpr uint32_t kSctlrOn    = (1u << 12) | (1u << 5) | (1u << 2) | (1u << 1) | (1u << 0);
constexpr uint32_t kTcr32Bit   = (1u << 23) | (3u << 12) | (1u << 10) | (1u << 8) | 32u;

constexpr uint32_t kTcr2_40Bit = 2u | (7u << 15);
constexpr uint32_t kMair0      = 0x44u | (0xffu << 8) | (0x04u << 16) | (0xf4u << 24);
constexpr uint32_t kAsid       = 0x2du;
constexpr uint32_t kSlotBase   = 0x80000000u;
constexpr uint32_t kSlotBytes  = 32u << 20;
constexpr uint32_t kSlots      = 4u;

inline uint64_t leafEntry(uint64_t pa) {
    return (pa & 0xfffffffff000ULL) | 3ULL | (1ULL << 10) | (2ULL << 8) | (3ULL << 6) | (1ULL << 11) | (3ULL << 53);
}

struct MapWin { IOMemoryMap *map = nullptr; uintptr_t va = 0; };

bool mapMmio(MapWin &w, uint64_t pa, uint64_t sz) {
    IODeviceMemory *m = IODeviceMemory::withRange(pa, sz);
    w.map = m ? m->map(kIOMapAnywhere | kIOMapInhibitCache) : nullptr;
    if (m) m->release();
    w.va = w.map ? static_cast<uintptr_t>(w.map->getVirtualAddress()) : 0;
    return w.va != 0;
}

inline uint32_t rd(uintptr_t b, uint32_t o) {
    uint32_t v = *reinterpret_cast<volatile uint32_t *>(b + o);
    __asm__ volatile("dsb ld" ::: "memory");
    return v;
}
inline void wr(uintptr_t b, uint32_t o, uint32_t v) {
    *reinterpret_cast<volatile uint32_t *>(b + o) = v;
    __asm__ volatile("dsb sy" ::: "memory");
}

void cleanRange(uintptr_t va, size_t size) {
    for (uintptr_t l = va & ~63ULL; l < va + size; l += 64u) {
        __asm__ volatile("dc civac, %0" :: "r"(l) : "memory");
    }
    __asm__ volatile("dsb sy" ::: "memory");
}

struct DpuState {
    MapWin mdss, gr0, gr1, cb, cb0;
    IOBufferMemoryDescriptor *ptBuf = nullptr;
    uintptr_t ptVa = 0;
    uint64_t ptPa = 0;
    uint32_t bank = 0, panel = 0, stride = 0, height = 0, flushMask = 0;
    uint32_t panelL3 = 0;
    bool live = false, va64 = false, tried = false;
    uint32_t found[8] = {};

} gDpu;

inline uint64_t *ptTable(uint32_t n) {
    return reinterpret_cast<uint64_t *>(gDpu.ptVa + (uintptr_t)n * 0x1000u);
}
inline uint64_t ptTablePa(uint32_t n) {
    return gDpu.ptPa + (uint64_t)n * 0x1000ULL;
}

bool tlbAll() {
    wr(gDpu.cb.va, 0x618u, 0u);
    wr(gDpu.cb.va, 0x7f0u, 0u);
    for (int i = 0; i < 1000 && (rd(gDpu.cb.va, 0x7f4u) & 1u); ++i) IODelay(10);
    return !(rd(gDpu.cb.va,0x7f4u)&1u);
}

void bankBack() {
    wr(gDpu.cb.va, 0x0u, gDpu.found[6]);
    tlbAll();
    wr(gDpu.cb.va, 0x58u, rd(gDpu.cb.va, 0x58u));
    wr(gDpu.cb.va, 0x20u, gDpu.found[1]);
    wr(gDpu.cb.va, 0x24u, gDpu.found[2]);
    wr(gDpu.cb.va, 0x30u, gDpu.found[3]);
    wr(gDpu.cb.va, 0x38u, gDpu.found[4]);
    wr(gDpu.cb.va, 0x3cu, gDpu.found[5]);
    if (gDpu.va64) wr(gDpu.cb.va, 0x10u, gDpu.found[0]);
}

static unsigned counter,front=Panel,pipeMask,te;
static Edge edge;
static unsigned frame(){return counter?rd(gDpu.mdss.va,counter):~0u;}
static void log3(const char *tag,unsigned a,unsigned b,unsigned c){
    char line[96];
    snprintf(line,sizeof line,"MARK DPU %s %x %x %x",tag,a,b,c);
    hes_record(line);
}
static Source boot[4];
static bool allowHalf,wide;
static Source readSource(uintptr_t r){
    return {rd(r,0),rd(r,4),rd(r,0x5c),rd(r,8)};
}
static Source wanted(unsigned i,bool half){
    if(!half)return boot[i];
    return {HalfFormat,HalfUnpack,HalfStride,boot[i].op};
}
static bool probe(){
    if(!mapMmio(gDpu.mdss,kMdssPa,kMdssSize))return false;
    const auto base=gDpu.mdss.va;
    // Stock HD224 display0 is INTF1. INTF2 is not a second panel.
    {
        constexpr auto off=Dsi[0];
        const unsigned t0=rd(base,off+0x214);
        const auto a=rd(base,off+0xac);
        IOSleep(25);
        const auto b=rd(base,off+0xac);
        const unsigned t1=rd(base,off+0x214);
        IOSleep(25);
        const auto c=rd(base,off+0xac);
        const unsigned t2=rd(base,off+0x214);
        log3("DSI",off,b-a,c-b);
        log3("TE",t1-t0,t2-t1,rd(base,off+0x284));
        if(t0!=~0u && t1!=~0u && t2!=~0u && t1!=t0 && t2!=t1 &&
           t1-t0<0x80000000u && t2-t1<0x80000000u)te=off+0x214;
        // A quiet command-mode panel can repeat a frame over a 25 ms sample.
        // Require two real increments, never substitute the TE timer for a latch.
        unsigned edges=unsigned(advances(a,b))+unsigned(advances(b,c));
        bool valid=(a==b || advances(a,b)) && (b==c || advances(b,c));
        unsigned prev=c;
        if(valid && edges==1 && te){
            for(unsigned n=0;n<4 && edges<2;n++){
                IOSleep(16);
                const auto cur=rd(base,off+0xac);
                if(cur==prev)continue;
                if(!advances(prev,cur)){valid=false;break;}
                ++edges;
                prev=cur;
            }
            log3("RECHECK",edges,c,prev);
        }
        if(valid && edges==2)counter=off+0xac;
    }
    Pipe p[4]={};
    for(unsigned i=0;i<4;i++){
        auto r=base+Vig[i];
        p[i]={rd(r,0x4c),rd(r,0x5c),rd(r,0x14),rd(r,0x18)};
        log3("VIG",i|(p[i].address==Panel?16u:0u)|((p[i].stride&65535)<<8),p[i].size,p[i].xy);
        if(p[i].address==Panel){
            pipeMask|=1u<<i;
            boot[i]=readSource(r);
            log3("SOURCE",i,boot[i].format,boot[i].unpack);
            log3("MODE",i,boot[i].pitch,boot[i].op);
            if(!linearBoot(boot[i]))allowHalf=false;
        }
    }
    gDpu.flushMask=layout(p,Panel);
    log3("PROFILE",counter,pipeMask,gDpu.flushMask);
    return counter && gDpu.flushMask && rd(base,Flush)==0;
}
static bool owns(unsigned expected,bool half=false){
    const auto base=gDpu.mdss.va;
    Pipe p[4]={};
    for(unsigned i=0;i<4;i++){
        auto r=base+Vig[i];
        p[i]={rd(r,0x4c),rd(r,0x5c),rd(r,0x14),rd(r,0x18)};
        if(pipeMask&(1u<<i)){
            const Source cur=readSource(r),ref=wanted(i,half);
            if(cur.format!=ref.format || cur.unpack!=ref.unpack || cur.pitch!=ref.pitch ||
               cur.op!=ref.op)return false;
        }
    }
    return gDpu.flushMask && layout(p,expected,half?HalfStride:Stride)==gDpu.flushMask;
}
static bool setup(){
    auto &d=gDpu;
    d.panel=Panel;d.height=H;d.stride=Stride;
    log3("SETUP",kDisplaySid,pipeMask,d.flushMask);
    if(!mapMmio(d.gr0,kSmmuPa,4096))return false;
    const unsigned stride=Stride,height=H;
    const uint32_t id0 = rd(gDpu.gr0.va, 0x20u);
    const uint32_t id1 = rd(gDpu.gr0.va, 0x24u);
    const uint32_t nsmr = id0 & 0xffu;
    const uint32_t ncb = id1 & 0xffu;
    const uint32_t page = (id1 & (1u << 31)) ? 0x10000u : 0x1000u;
    const uint32_t numpage = 1u << (((id1 >> 28) & 7u) + 1u);

    log3("SMMU",id0,id1,nsmr);
    if(!nsmr || nsmr>128 || !ncb || id0==~0u || id1==~0u)return false;
    uint32_t smrN = ~0u, s2cr = 0;
    for (uint32_t i = 0; i < nsmr && i < 128u; ++i) {
        const uint32_t smr = rd(gDpu.gr0.va, 0x800u + 4u * i);
        if ((smr >> 31) && (((kDisplaySid ^ smr) & ~(smr >> 16) & 0x7fffu) == 0u)) {
            if (smrN != ~0u) {
                IOLog("HES DPU: REFUSED: multiple SMRs (%u, %u)\n", smrN, i);
                return false;
            }
            log3("SMR",i,smr,rd(d.gr0.va,0xc00+4*i));
            if(((smr>>16)&0x7fffu)&~2u)return false;
            smrN = i;
            s2cr = rd(gDpu.gr0.va, 0xc00u + 4u * i);
        }
    }
    if (smrN == ~0u || ((s2cr >> 16) & 3u) != 0u || (s2cr & 0xffu) >= ncb) {
        IOLog("HES DPU: REFUSED: no display route (SMR=%d S2CR=%08x)\n", (int)smrN, s2cr);
        return false;
    }
    gDpu.bank = s2cr & 0xffu;
    log3("ROUTE",smrN,gDpu.bank,page);
    for(unsigned i=0;i<nsmr;i++){
        if(i==smrN || !(rd(d.gr0.va,0x800+4*i)>>31))continue;
        const unsigned route=rd(d.gr0.va,0xc00+4*i);
        if((route&0x300ff)==d.bank){log3("SHARED",i,route,d.bank);return false;}
    }
    if(uint64_t(numpage+gDpu.bank)*page+4096>0x100000)return false;
    if (!mapMmio(gDpu.gr1, kSmmuPa + page, 0x1000ULL) ||
        !mapMmio(gDpu.cb, kSmmuPa + (uint64_t)(numpage + gDpu.bank) * page, 0x1000ULL)) {
        IOLog("HES DPU: REFUSED: bank %u map failed\n", gDpu.bank);
        return false;
    }
    const uint32_t cbar = rd(gDpu.gr1.va, 4u * gDpu.bank);
    gDpu.va64 = (rd(gDpu.gr1.va, 0x800u + 4u * gDpu.bank) & 1u) != 0u;
    gDpu.found[0] = rd(gDpu.cb.va, 0x10u);
    gDpu.found[1] = rd(gDpu.cb.va, 0x20u);
    gDpu.found[2] = rd(gDpu.cb.va, 0x24u);
    gDpu.found[3] = rd(gDpu.cb.va, 0x30u);
    gDpu.found[4] = rd(gDpu.cb.va, 0x38u);
    gDpu.found[5] = rd(gDpu.cb.va, 0x3cu);
    gDpu.found[6] = rd(gDpu.cb.va, 0x00u);
    gDpu.found[7] = rd(gDpu.cb.va, 0x04u);

    log3("BANK",cbar,d.found[6],rd(d.cb.va,0x58));
    if((rd(d.cb.va,0x58)&kFsrFault) || !d.va64)return false;
    if (((cbar >> 16) & 3u) != 1u || (gDpu.found[6] & 1u)) {
        IOLog("HES DPU: REFUSED: bank %u not stage1-off (CBAR=%08x SCTLR=%08x)\n",
                          gDpu.bank, cbar, gDpu.found[6]);
        return false;
    }

    const uint64_t panelBytes = (uint64_t)stride * height;
    gDpu.panelL3 = (uint32_t)((((gDpu.panel & 0x1fffffu) + panelBytes) + 0x1fffffu) >> 21);
    const uint32_t slotL3 = kSlots * (kSlotBytes >> 21);
    const uint32_t nPages = 3u + slotL3 + gDpu.panelL3;
    const size_t totalBytes = (size_t)nPages * 0x1000u;

    gDpu.ptBuf = IOBufferMemoryDescriptor::inTaskWithPhysicalMask(
        kernel_task, static_cast<IOOptionBits>(kIOMemoryPhysicallyContiguous) | static_cast<IOOptionBits>(kIODirectionInOut),
        totalBytes, 0x000000fffffff000ULL);
    if (!gDpu.ptBuf || gDpu.ptBuf->prepare() != kIOReturnSuccess) {
        IOLog("HES DPU: REFUSED: page table alloc failed (%u pages)\n", nPages);
        return false;
    }
    IOByteCount segLen = 0;
    gDpu.ptPa = gDpu.ptBuf->getPhysicalSegment(0, &segLen, kIOMemoryMapperNone);
    gDpu.ptVa = reinterpret_cast<uintptr_t>(gDpu.ptBuf->getBytesNoCopy());
    if (!gDpu.ptPa || (gDpu.ptPa&4095) || gDpu.ptPa+totalBytes>(1ull<<40) || !gDpu.ptVa || segLen < totalBytes) {
        IOLog("HES DPU: REFUSED: page table non-contiguous (seg=%llu < %zu)\n",
                          (unsigned long long)segLen, totalBytes);
        return false;
    }
    memset(reinterpret_cast<void *>(gDpu.ptVa), 0, totalBytes);

    ptTable(0)[kSlotBase >> 30] = ptTablePa(1) | 3ULL;
    ptTable(0)[gDpu.panel >> 30] = ptTablePa(2) | 3ULL;
    for (uint32_t k = 0; k < slotL3; ++k) {
        ptTable(1)[((kSlotBase >> 21) & 0x1ffu) + k] = ptTablePa(3u + k) | 3ULL;
    }
    for (uint32_t k = 0; k < gDpu.panelL3; ++k) {
        ptTable(2)[((gDpu.panel >> 21) & 0x1ffu) + k] = ptTablePa(3u + slotL3 + k) | 3ULL;
    }
    {
        uint64_t *l3 = ptTable(3u + slotL3);
        const uint32_t first = (gDpu.panel >> 12) & 0x1ffu;
        for (uint64_t off = 0; off < panelBytes; off += 0x1000ULL) {
            l3[first + (off >> 12)] = leafEntry(gDpu.panel + off);
        }
    }
    cleanRange(gDpu.ptVa, totalBytes);

    if(!owns(Panel) || rd(d.gr0.va,0xc00+smrN*4)!=s2cr || rd(d.cb.va,0)!=d.found[6] ||
       rd(d.mdss.va,Flush)!=0)return false;
    const auto before=frame();
    wr(d.cb.va,0x10,kTcr2_40Bit);
    wr(d.cb.va,0x20,uint32_t(d.ptPa));
    wr(d.cb.va,0x24,uint32_t(d.ptPa>>32)|(kAsid<<16));
    wr(d.cb.va,0x30,kTcr32Bit);
    wr(d.cb.va,0x38,kMair0);
    wr(d.cb.va,0x3c,0);
    if(!tlbAll()){bankBack();return false;}
    wr(d.cb.va,0,kSctlrOn);
    IOSleep(35);
    if(!(rd(d.cb.va,0)&1) || (rd(d.cb.va,0x58)&kFsrFault) || !advances(before,frame())){
        log3("BANK_FAIL",rd(d.cb.va,0x58),before,frame());
        bankBack();return false;
    }
    return true;
}

// Slots 0/1 are converted FP16 frames. Slots 2/3 pin the original RGhA or BGRA surface.
// All calls are serialized by the primary display work loop.
struct Slot {
    IOMemoryDescriptor *memory;
    OSObject *surface;
    uint32_t *cpu;
    bool prepared,half;
    void clear(){
        if(prepared)memory->complete();
        if(memory)memory->release();
        if(surface)surface->release();
        *this={};
    }
};
static Slot slots[kSlots];
static unsigned flips,attempt,reported,repeatedHalf;
constexpr unsigned addr(unsigned n){return kSlotBase+n*kSlotBytes;}
static void publishFront(unsigned address){
    // Only 0/1 are wired for the rest of the boot. 2/3 can be unbound and
    // recycled by WindowServer, so never publish even a BGRA direct surface.
    static_assert(Stride==5760 && H==2304 && W==1440);
    uintptr_t cpu=0;
    if(address==addr(0) || address==addr(1))
        cpu=reinterpret_cast<uintptr_t>(slots[address==addr(1)].cpu);
    __atomic_store_n(&hes_panic_bgra,cpu,__ATOMIC_RELEASE);
    front=address;
}
static bool unbind(unsigned n){
    if(front==addr(n))return false;
    auto table=ptTable(3+n*(kSlotBytes>>21));
    memset(table,0,HalfPages*8);
    cleanRange(reinterpret_cast<uintptr_t>(table),HalfPages*8);
    if(!tlbAll()){
        log3("TLB_FAIL",n,front,frame());
        gDpu.live=false;
        return false; // quarantine the descriptor until reboot
    }
    if(n==repeatedHalf)repeatedHalf=0;
    slots[n].clear();
    return true;
}
static bool bind(unsigned n){
    Slot &s=slots[n];
    const unsigned pages=s.half?HalfPages:Pages;
    if(front==addr(n) || !s.memory || s.memory->getLength()<pages*4096ull ||
       s.memory->prepare()!=kIOReturnSuccess)return false;
    s.prepared=true;
    uint64_t *table=ptTable(3+n*(kSlotBytes>>21));
    static_assert(Bytes%4096==0 && HalfPages<kSlotBytes/4096);
    for(unsigned i=0;i<pages;){
        IOByteCount span=0;
        uint64_t pa=s.memory->getPhysicalSegment(uint64_t(i)*4096,&span,kIOMemoryMapperNone);
        if(span<4096)return false;
        const unsigned end=span/4096>=pages-i?pages:i+unsigned(span/4096);
        for(;i<end;i++,pa+=4096){
            if(!validPage(pa))return false;
            table[i]=leafEntry(pa);
        }
    }
    cleanRange(reinterpret_cast<uintptr_t>(table),pages*8);
    return tlbAll();
}
static bool gpuDone(){
    unsigned a=0,b=0,c=0,d=0;
    return native_adreno_both_rings_fences(&a,&b,&c,&d) && ready(a,b) && ready(c,d);
}
static void program(unsigned address,bool half,bool change){
    // Stage all active partitions before issuing the single CTL0 flush.
    for(unsigned i=0;i<4;i++)if(pipeMask&(1u<<i)){
        auto r=gDpu.mdss.va+Vig[i];
        if(change){
            Source src=wanted(i,half);
            wr(r,0,src.format);
            wr(r,4,src.unpack);
            wr(r,0x5c,src.pitch);
        }
        wr(r,0x4c,address);
    }
    wr(gDpu.mdss.va,Flush,gDpu.flushMask);
}
static bool latched(){
    // Require a refresh edge AFTER the shadow register flush, not just a posted store.
    unsigned first=~0u;
    for(unsigned i=0;i<50;i++){
        if(rd(gDpu.cb.va,0x58)&kFsrFault)return false;
        if(!(rd(gDpu.mdss.va,Flush)&gDpu.flushMask)){
            const auto f=frame();
            if(first==~0u)first=f;
            else if(advances(first,f))return true;
        }
        IOSleep(1);
    }
    return false;
}
static bool switchTo(unsigned next,bool half=false){
    if(!gDpu.live)return false;

    auto base=gDpu.mdss.va;
    bool clean=rd(base,Flush)==0 && !(rd(gDpu.cb.va,0x58)&kFsrFault);
    if(!clean || !owns(front,wide)){
        log3("LOST",front,rd(base,Flush),rd(gDpu.cb.va,0x58));
        gDpu.live=false;
        return false;
    }
    if(next==front)return half==wide;
    {
        program(next,half,half!=wide);
        if(latched() && owns(next,half)){
            wide=half;
            publishFront(next);
            if(next==Panel || next>=addr(2))repeatedHalf=0;
            if(next!=Panel){
                ++flips;
                unsigned kind=half?4:(next>=addr(2)?2:1);
                if(!(reported&kind) || flips<=4 || !(flips&(flips-1)))
                    log3(half?"RGBA16":kind==2?"ZERO":"FP16",flips,(next-kSlotBase)/kSlotBytes,frame());
                reported|=kind;
            }
            return true;
        }
    }
    log3("REVERT",rd(base,Flush),rd(gDpu.cb.va,0x58),frame());
    gDpu.live=false;
    // Keep all pages pinned if recovery cannot be confirmed. Never disable
    // translation with a nonidentity slot potentially still being fetched.
    bool restored=false;
    if(owns(next,half) && !(rd(base,Flush)&~gDpu.flushMask)){
        program(Panel,false,half || wide);
        restored=latched() && owns(Panel);
    }
    if(restored){
        bankBack();
        publishFront(Panel);wide=false;
    }
    log3("ROLLBACK",restored,rd(base,Flush),frame());
    return false;
}
} // namespace
extern "C" void hes_dpu_start(uint64_t pa,unsigned w,unsigned h,unsigned stride){
    unsigned enabled=0;
    if(gDpu.tried || pa!=Panel || w!=W || h!=H || stride!=Stride ||
       !PE_parse_boot_argn("hes-dpu",&enabled,sizeof enabled) || !enabled)return;
    gDpu.tried=true;
    allowHalf=enabled==3;
    const bool valid=probe();
    if(valid && (enabled==2 || enabled==3))gDpu.live=setup();
    log3("HALF",allowHalf && gDpu.live,HalfFormat,HalfUnpack);
    log3("START",enabled,valid,gDpu.live);
}
// 0 = software timer, 1 = poll again, 2 = send one notification.
extern "C" unsigned hes_dpu_sync(uint64_t now,uint64_t interval){
    if((!counter && !te) || edge.disabled)return 0;
    const unsigned current=te?rd(gDpu.mdss.va,te):frame();
    if(!edge.poll(current,now,interval,te!=0))return 1;
    if(edge.disabled){
        if(te && counter){
            log3("TE_FAIL",te,counter,current);
            te=0;edge={};
            return 0;
        }
        log3("TIMER",te,counter,current);
        return 0;
    }
    static unsigned n;
    if(++n<=2 || !(n&1023))log3("VSYNC",n,te?1:2,current);
    return 2;
}
extern "C" void hes_dpu_boot(){
    if(gDpu.live && front!=Panel)switchTo(Panel);
}
// Called by the same serialized presenter just after a successful latch.
extern "C" unsigned hes_dpu_front(){
    if(!gDpu.live || front==Panel)return kSlots;
    return (front-kSlotBase)/kSlotBytes;
}
static bool directSurface(OSObject *surface,IOMemoryDescriptor *memory,bool half){
    if(half && !allowHalf)return false;
    if(!gDpu.live || !surface || !memory || !gpuDone())return false;
    for(unsigned i=2;i<4;i++)if(slots[i].memory==memory){
        // Retaining a descriptor does not prevent in-place producer writes.
        // Once confirmed, keep the alternating CPU targets for RGhA frames.
        // The slot owns the descriptor, even if its surface wrapper changes.
        if(front==addr(i)){
            if(half && wide && !repeatedHalf){
                repeatedHalf=i;
                if(!(reported&8)){reported|=8;log3("REUSE",flips,i,frame());}
            }
            return false;
        }
        if(half && repeatedHalf==i)return false;
        if(slots[i].surface==surface)
            return slots[i].half==half && switchTo(addr(i),half);
    }
    const unsigned n=front==addr(2)?3:2;
    Slot &s=slots[n];
    if(s.memory && !unbind(n))return false;
    memory->retain();surface->retain();
    s.memory=memory;s.surface=surface;s.half=half;
    if(!bind(n)){log3("MAP_FAIL",n,0,0);unbind(n);return false;}
    if(!gpuDone())return false;
    return switchTo(addr(n),half);
}
extern "C" bool hes_dpu_bgra(OSObject *surface,IOMemoryDescriptor *memory){
    return directSurface(surface,memory,false);
}
extern "C" bool hes_dpu_rgba16(OSObject *surface,IOMemoryDescriptor *memory){
    return directSurface(surface,memory,true);
}
extern "C" uint32_t *hes_dpu_target(){
    // Slots 0/1 are CPU-written, never submitted to the GPU. A busy
    // unrelated ring must not force a flip back to the stale boot image.
    // The caller waits for source writes separately before reading pixels.
    if(!gDpu.live)return nullptr;
    attempt=front==addr(0)?1:0;
    Slot &s=slots[attempt];
    if(!s.cpu){
        auto buffer=IOBufferMemoryDescriptor::inTaskWithOptions(kernel_task,kIODirectionInOut,Bytes,4096);
        s.memory=buffer;
        if(!buffer || !(s.cpu=static_cast<uint32_t *>(buffer->getBytesNoCopy())) || !bind(attempt)){
            log3("MAP_FAIL",attempt,0,0);
            unbind(attempt);hes_dpu_boot();gDpu.live=false;return nullptr;
        }
    }
    return s.cpu;
}
extern "C" bool hes_dpu_commit(uint32_t *pixels){
    if(!pixels || pixels!=slots[attempt].cpu || front==addr(attempt))return false;
    const bool leavingHalf=wide;
    cleanRange(reinterpret_cast<uintptr_t>(pixels),Bytes);
    if(!switchTo(addr(attempt)))return false;
    // Repeatedly changing the split pipes' pitch and unpack mode on adjacent
    // flips can expose partial frames. Keep native BGRA flips available.
    if(leavingHalf && allowHalf){
        static bool seen;
        static unsigned last;
        if(repeatedHalf || (seen && unsigned(flips-last)<=8)){
            allowHalf=false;
            log3("STABLE",repeatedHalf ? flips-1 : last,flips,frame());
        }
        last=flips;
        seen=true;
    }
    return true;
}
