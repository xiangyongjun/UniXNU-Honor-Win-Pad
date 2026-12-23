#ifndef HES_QUIET_BOOT
static constexpr unsigned hesBootFrames=24;
#else
extern "C++" {
#include "boot_poll.h"
}
#endif
#ifdef HES_RAM_RETURN
extern "C" boolean_t pmap_valid_page(ppnum_t);
extern "C" boolean_t pmap_bootloader_page(ppnum_t);
extern "C" boolean_t pmap_valid_address(uint64_t);
extern "C" uint64_t vm_first_phys,vm_last_phys,vm_outside_first_phys,vm_outside_last_phys;
extern "C++" {
#include "../ufs/occupancy179.h"
#include "../ufs/lease139.h"
#include "../ufs/snapshot.h"
}
static hesufs::Occupancy179 hesOccupancy;
static vm_offset_t hesGrPage,hesGrAttr,hesLateHciPage;
static hesufs::LateHci hesLateHci;
#ifdef HES_EXIT_RECORD
extern "C" uint32_t armcpu_spi_observe(uint32_t);
extern "C" int armcpu_spi_claim(uint32_t,void *,bool);
static uint32_t hesEarlySpi;
#ifdef HES_ACTIVE_BATCH
static vm_offset_t hesBatchMode;
#endif
#endif
#ifdef HES_EXIT_RECORD
static unsigned hesExitDelta=0xffff;
#endif
static unsigned hesSlotWords[2];
static void hesAuditRoutes(vm_offset_t base){
    auto read=[base](unsigned off)->uint32_t{
        uint32_t v=*reinterpret_cast<volatile uint32_t *>(base+off);
        __asm__ volatile("dsb sy" ::: "memory");
        return v;
    };
    if(!base || hesOccupancy.failure)return;
    hesSlotWords[0]=read(0x80c);
    hesSlotWords[1]=read(0xc0c);
    hesOccupancy.sample(read);
    if(hesSlotWords[0]!=read(0x80c) || hesSlotWords[1]!=read(0xc0c))
        hesOccupancy.failure|=64;
}
static unsigned hesPageReport[2];
static unsigned hesUfsSamples,hesRouteReport[2],hesPeerSlot,hesPeer[2],hesHciReport[6];
#endif
#ifdef HES_PRE122
#include "recheck122.inc"
#endif
#ifdef HES_PRE121
#include "pre121.inc"
#elif defined(HES_PRE120)
#include "pre120.inc"
#elif defined(HES_PRE119)
#include "pre119.inc"
#else
#include "bank114.inc"
#endif
#include "check118.h"
extern "C" boolean_t PE_parse_boot_argn(const char *,void *,int);
static void hesShow118(volatile uint32_t *screen,unsigned pass,unsigned state,uint32_t a,uint32_t b){
    unsigned y=1780+pass*210;
    for(unsigned r=y;r<y+200;r++)
        for(unsigned x=0;x<panelW;x++)screen[r*panelW+x]=0xff101d32;
    char label[]="D118 P1 S0";
    label[6]+=pass; label[9]+=state;
    cardText(screen,panelW,85,y+6,label,18,state==8?0xff50efbc:0xffffbd4a);
    hesRow(screen,y+110,pass?'B':'A',a,b);
    __asm__ volatile("dsb sy" ::: "memory");
    IOLog("HES D118 P%u S%u %08x %08x\n",pass+1,state,a,b);
}
static void hesCheckPanel118(volatile uint32_t *screen
#ifdef HES_EXIT_RECORD
    ,hesufs::ExitRecord &record
#endif
){
    uint32_t slot=0,base=0,tag=0;
    bool found=PE_parse_boot_argn("heshold117",&slot,sizeof(slot));
    unsigned state=hesDecode117(found,slot,base);
    if(state==8 && (!PE_parse_boot_argn("hestag118",&tag,sizeof(tag)) || !tag || tag>0x7fffffff)) state=2;
    if(state!=8){hesShow118(screen,0,state,base,0);return;}
    hesShow118(screen,0,3,base,65536);
    IODeviceMemory *mem=IODeviceMemory::withRange(base,65536);
    if(!mem)return;
    IOMemoryMap *m=mem->map(kIOMapAnywhere|kIOMapReadOnly|kIOMapCopybackCache);
    if(m && m->getVirtualAddress() && m->getLength()==65536 && m->getPhysicalAddress()==base){
        auto words=reinterpret_cast<const volatile uint32_t *>(m->getVirtualAddress());
        uint32_t first=0,second=0;
        hesShow118(screen,0,4,base,65536);
        state=hesCheck118(words,base,tag,first);
        hesShow118(screen,0,state,base,65536);
#ifdef HES_QUIET_BOOT
        IOSleep(HesBootPoll::handoffMs);
#else
        IOSleep(2000);
#endif
        state=hesCheck118(words,base,tag,second);
#ifdef HES_EXIT_RECORD
        if(!first && !second && !record.capture(words,base,tag))state=5;
#endif
        hesShow118(screen,1,state,first,second);
    }
    if(m)m->release();
    mem->release();
}
static void hesRun118(volatile uint32_t *screen){
#ifdef HES_EXIT_RECORD
    hesufs::ExitRecord record{};
    hesCheckPanel118(screen,record);
#ifdef HES_RAM_RETURN
    hesExitDelta=(record.runtimeProbe()<<24)|(record.imageProbe()<<20)|(record.pathProbe()<<16)|(record.hostProbe()<<12)|record.exitDelta();
#endif
    hesUfs121(screen,record);
#else
    hesCheckPanel118(screen);
#ifdef HES_PRE121
    hesUfs121(screen);
#elif defined(HES_PRE120)
    hesUfs120(screen);
#elif defined(HES_PRE119)
    hesUfs119(screen);
#else
    hesUfs114(screen);
#endif
#endif
}

#ifdef HES_RAM_RETURN
#include "reason146.inc"
#ifdef HES_SYSTEM_ROOT
extern "C" unsigned hes_ws_state,hes_ws_count,hes_ws_abort_state;
extern "C" unsigned hes_ws_trace_state;
extern "C" char hes_ws_trace[3][96];
extern "C" char hes_ws_line[96],hes_ws_abort[96];
static inline void hesGuiText(volatile uint32_t *screen,unsigned top,const char *msg,bool presenter=false){
#ifdef HES_QUIET_BOOT
    return;
#endif
	static const uint16_t glyphs[128] = {29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,29314,0,29314,29314,29314,29314,21157,29314,29314,10530,8778,29314,1488,20,448,2,4772,31599,11415,29671,29647,23497,31183,31215,29257,31727,31695,1040,29314,29314,3640,29314,29314,29314,11245,27566,14627,27502,31143,31140,14699,23533,29847,4714,23469,18727,24557,24573,11114,27556,11131,27565,14798,29842,23407,23402,23549,23213,23186,29351,29314,29314,29314,29314,7,29314,11245,27566,14627,27502,31143,31140,14699,23533,29847,4714,23469,18727,24557,24573,11114,27556,11131,27565,14798,29842,23407,23402,23549,23213,23186,29351,29314,29314,29314,29314,29314};
    bool ended=false;
    for(unsigned i=0;i<96;i++){
        if((!presenter && __atomic_load_n(&hesDesktopFrame,__ATOMIC_ACQUIRE)) ||
           __atomic_load_n(&hes_message_ready,__ATOMIC_ACQUIRE))return;
        if(!ended && !msg[i])ended=true;
        unsigned c=ended?' ':static_cast<unsigned char>(msg[i]);
        unsigned bits=glyphs[c>=32 && c<127?c:' '];
        for(unsigned y=0;y<44;y++){
            auto row=screen+panelW*(top+48*(i/48)+y)+96+24*(i%48);
            for(unsigned x=0;x<24;x++)
                row[x]=(y<30 && x<18 && (bits&(1u<<(14-y/6*3-x/6))))?0xffffffff:0xff101d32;
        }
    }
}
#endif
#include "storage-registry.inc"
extern "C++" {
#include "../ufs/pool_probe.h"
#include "../ufs/rehearse.h"
}
#include "ufs-resource.inc"
#include "ufs-observer.inc"
#ifdef HES_ACTIVE_BATCH
#include "batch.inc"
#ifdef HES_JOINT_USB
#include "joint.inc"
#endif
#endif
#ifdef HES_DESKTOP
extern "C" void hes_adreno840_probe(void);
extern "C" void hesMetalSnapshot(char *,char *,char *,char *);
#ifdef HES_HWSCHED_RENDER
extern "C" const char *hesGmuStopText();
extern "C" const char *hesGmuSequence();
extern "C" const char *hesGmuDetail(unsigned);
extern "C" unsigned hesGmuRetiredFence();
#endif
extern "C" unsigned hes_load_status[8];
extern "C" volatile uint64_t native_ram_block_writes, native_ram_block_failures;
extern "C" unsigned hes_loader_state;
extern "C" char hes_loader_result[96];
extern "C" unsigned hes_gpu_step,hes_metal_stage,hes_metal_rc;
#endif
#ifdef HES_SYSTEM_ROOT
extern "C" void hes_record(const char *);
#endif
#if defined(HES_DESKTOP) && defined(HES_SYSTEM_ROOT)
#ifdef HES_SCANOUT_SYNC
#include "scanout_sync.h"
#ifdef HES_HWSCHED_RENDER
// HES .117 gcc-canoe.ko branch offsets relative to GCC at 0x100000.
// Only observe HF/SF CBCR. Never change gates or access DSI/PLL here.
extern "C" void hesGmuLate(unsigned);
static uintptr_t hesGccDisplay;
extern "C" void hesDisplayReadback(unsigned phase,unsigned n,unsigned long long base,unsigned stride){
    if(phase==3)hesGmuLate(n);
    const auto regs=reinterpret_cast<volatile const uint32_t *>(
        __atomic_load_n(&hesGccDisplay,__ATOMIC_ACQUIRE));
    unsigned hf=~0u,sf=~0u;
    if(regs){
        __asm__ volatile("dsb sy" ::: "memory");
        hf=regs[0x1c/4]; sf=regs[0x08/4];
        __asm__ volatile("dsb sy" ::: "memory");
    }
    char msg[96];
    snprintf(msg,sizeof msg,"MARK AXI p=%u n=%u fb=%llx stride=%u hf=%x sf=%x",phase,n,base,stride,hf,sf);
    hes_record(msg);
}
#endif
#endif
extern "C" void hes_note_frame(unsigned bit){
#ifdef HES_QUIET_BOOT
    if(bit==12 || bit==13)hes_first_mark(bit-9);
#endif
    const unsigned mask=1u<<bit;
    if(__atomic_load_n(&hes_gui_events,__ATOMIC_ACQUIRE)&mask)return;
    if(__atomic_fetch_or(&hes_gui_events,mask,__ATOMIC_ACQ_REL)&mask)return;
    hes_record(bit==11?"MARK initial blank fill":bit==12?"MARK surface transfer":"MARK swap retired");
}
// Sample after CPU stores and their barrier, before retiring this swap.
// A successful memory copy does not imply a panel update. Never log pixels.
// A boot cursor or leftover text may light very few points. Keep sampling
// later frames at powers of two even when the first one was not all black.
static void hesMeasureFrame(const volatile unsigned *dst,unsigned long long bytes,
                            unsigned w,unsigned h,unsigned stride,unsigned path,
                            const void *src,unsigned long long pitch,const unsigned char *table){
    static unsigned copies;
    if(!dst || (reinterpret_cast<uintptr_t>(dst)&3u) || w!=panelW || h!=panelH ||
       stride!=panelW*4 || bytes<(unsigned long long)stride*h ||
       __atomic_load_n(&hes_message_ready,__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&copies,__ATOMIC_RELAXED)>=256)return;
    unsigned n=path?__atomic_add_fetch(&copies,1u,__ATOMIC_RELAXED):0;
    if(n>256 || (n>8 && (n&(n-1))))return;
    unsigned lit=0,rows=0,bg=0,expected=0,diff=0;
    // Reuse the 16x24 comparison points. Each cell averages 16 samples.
    unsigned from[24]={},to[24]={};
    const auto luma=[](unsigned c){
        return (77*((c>>16)&255)+150*((c>>8)&255)+29*(c&255))>>8;
    };
    for(unsigned row=0;row<24;row++){
        const unsigned y=(row*2+1)*h/48;
        const unsigned before=lit;
        for(unsigned col=0;col<16;col++){
            const unsigned x=(col*2+1)*w/32;
            const unsigned rgb=dst[y*panelW+x]&0x00ffffffu;
            if(rgb)++lit;
            if(rgb==0x101d32 || rgb==0x101020)++bg;
            if(src){
                uint64_t p;
                __builtin_memcpy(&p,static_cast<const unsigned char *>(src)+pitch*y+8*x,8);
                unsigned value=0;
                for(unsigned i=0;i<3;i++,p>>=16)
                    value=(value<<8)|((p&0x8000)?0:table[p&0x7fff]);
                if(value)++expected;
                if(value!=rgb)++diff;
                const unsigned cell=(row/4)*4+col/4;
                from[cell]+=luma(value);
                to[cell]+=luma(rgb);
            }
        }
        if(lit!=before)++rows;
    }
    char summary[80];
    if(src && n>=8){
        char a[25]={},b[25]={};
        const char *hex="0123456789abcdef";
        for(unsigned i=0;i<24;i++){
            a[i]=hex[from[i]>>8];
            b[i]=hex[to[i]>>8];
        }
        snprintf(summary,sizeof(summary),"MARK TILE %u src=%s dst=%s",n,a,b);
        hes_record(summary);
    }
    if(src)snprintf(summary,sizeof(summary),"MARK GOP copy=%u path=2 src=%u dst=%u diff=%u rows=%u bg=%u",n,expected,lit,diff,rows,bg);
    else snprintf(summary,sizeof(summary),"MARK GOP copy=%u path=%u nonzero=%u/384",n,path,lit);
    hes_record(summary);
}
extern "C" void hes_scanout_sample(const volatile unsigned *dst,unsigned long long bytes,
                                    unsigned w,unsigned h,unsigned stride,unsigned path){
    hesMeasureFrame(dst,bytes,w,h,stride,path,nullptr,0,nullptr);
}
// Called only after a successful half-float conversion, with both mappings
// retained. Use the converter's own table and ignore alpha on both sides.
extern "C" void hes_compare_half(const volatile unsigned *dst,unsigned long long bytes,
                                 unsigned w,unsigned h,unsigned stride,const void *src,
                                 unsigned long long length,unsigned long long pitch,const unsigned char *table){
    const unsigned row=panelW*8;
    if(!src || !table || pitch<row || length<row || pitch>(length-row)/(panelH-1))return;
    hesMeasureFrame(dst,bytes,w,h,stride,2,src,pitch,table);
}
// Only the synchronous full-frame presenter can annotate a black conversion.
// Don't infer black from the sparse grid or poll the mapping after retirement.
static unsigned hesSawColor;
#ifdef HES_JOINT_USB
// Publish one immutable summary. Do not retain the surface or its mapping.
static unsigned hesSmallState;
static char hesSmallText[96];
#endif
extern "C" bool hes_offline_frames(){
#ifdef HES_JOINT_USB
    return __atomic_load_n(&hesUsbExit,__ATOMIC_ACQUIRE)!=~0u &&
           !__atomic_load_n(&hesSawColor,__ATOMIC_ACQUIRE) &&
           !__atomic_load_n(&hes_message_ready,__ATOMIC_ACQUIRE);
#else
    return false;
#endif
}
extern "C" void hes_black_frame(volatile unsigned *dst,unsigned long long bytes,
        unsigned w,unsigned h,unsigned stride,unsigned n,unsigned raw,unsigned alpha,
        unsigned lit,const char *fences,const unsigned *box){
    if(!dst || (reinterpret_cast<uintptr_t>(dst)&3u) || w!=panelW || h!=panelH ||
       stride!=4*panelW || bytes<(unsigned long long)stride*h || !n || n>256 ||
       raw>w*h || alpha>w*h || lit>w*h || !fences)return;
    if(lit){
#ifdef HES_JOINT_USB
        // A small patch may be the pointer alone. Never draw over it.
        if(hes_offline_frames() && box && lit<=1024 && box[0]<=box[2] && box[2]<w &&
           box[1]<=box[3] && box[3]<h && box[2]-box[0]<128 && box[3]-box[1]<128 &&
           lit<=(box[2]-box[0]+1)*(box[3]-box[1]+1)){
            unsigned empty=0;
            if(__atomic_compare_exchange_n(&hesSmallState,&empty,1u,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)){
                snprintf(hesSmallText,sizeof hesSmallText,"FIRST SMALL %u LIT %u XY %u %u TO %u %u",
                         n,lit,box[0],box[1],box[2],box[3]);
                __atomic_store_n(&hesSmallState,2u,__ATOMIC_RELEASE);
            }
            return;
        }
#endif
        __atomic_store_n(&hesSawColor,1u,__ATOMIC_RELEASE);
        return;
    }
#ifdef HES_JOINT_USB
    if(!hes_offline_frames())return;
    char summary[96];
    snprintf(summary,sizeof(summary),"BLACK %u RAW %u ALPHA %u WS %u USB %X",n,raw,alpha,
        __atomic_load_n(&hes_ws_count,__ATOMIC_RELAXED),__atomic_load_n(&hesUsbExit,__ATOMIC_ACQUIRE));
    hesGuiText(dst,90,summary,true);
    hesGuiText(dst,190,fences,true);
    if(__atomic_load_n(&hesSmallState,__ATOMIC_ACQUIRE)==2)
        hesGuiText(dst,1090,hesSmallText,true);
#ifdef HES_HWSCHED_RENDER
    if(const char *seq=hesGmuSequence())hesGuiText(dst,390,seq,true);
    for(unsigned slot=0;slot<6;++slot)
        if(const char *text=hesGmuDetail(slot))hesGuiText(dst,490+100*slot,text,true);
    if(const char *failure=hesGmuStopText())hesGuiText(dst,290,failure,true);
    else {
        snprintf(summary,sizeof summary,"GMU DONE %u",hesGmuRetiredFence());
        hesGuiText(dst,290,summary,true);
    }
#endif
    __asm__ volatile("dsb sy" ::: "memory");
#endif
}
// Stamp only the initial, validated all-layers-off boot fill, synchronously
// on the presenter. No polling writer after handoff or on later standby.
extern "C" void hes_boot_blank(volatile unsigned *dst,unsigned w,unsigned h,unsigned stride){
    hes_note_frame(11);
    if(!dst || w!=panelW || h!=panelH || stride!=4*panelW ||
       __atomic_load_n(&hes_message_ready,__ATOMIC_ACQUIRE) ||
       (__atomic_load_n(&hes_gui_events,__ATOMIC_ACQUIRE)&(1u<<12)) ||
       __atomic_load_n(&hesDesktopFrame,__ATOMIC_ACQUIRE))return;
    unsigned usb=~0u,submitted=0;
#ifdef HES_JOINT_USB
    usb=__atomic_load_n(&hesUsbExit,__ATOMIC_ACQUIRE);
    submitted=__atomic_load_n(&hes_gpu_clients,__ATOMIC_RELAXED);
#endif
    char status[96]={};
    snprintf(status,sizeof(status),"BOOT BLANK APP %u WS EXITS %u USB %X",submitted,
             __atomic_load_n(&hes_ws_count,__ATOMIC_RELAXED),usb);
    hesGuiText(dst,90,status);
    __asm__ volatile("dsb sy" ::: "memory");
}
#endif
static void hesRunAndReturn(volatile uint32_t *screen){
    hesRun118(screen);
    if(hes_frame_state!=8 || hes_frame_count!=hesBootFrames)return;
    IOLog("HES RAM return D146 after observation\n");
    unsigned publish=hesPublishObserver(),seen=hesFindObserver();
    unsigned first=0,second=0;
    unsigned early=hesStorageServices(first);
    unsigned probe=seen,tries=0;
#ifdef HES_QUIET_BOOT
    if(hesObserver)probe=HesBootPoll::observer(seen,hesFindObserver,[](unsigned ms){IOSleep(ms);},tries);
#else
    while(hesObserver && (probe==3 || probe==4) && tries<10){
        IOSleep(100);
        ++tries;
        probe=hesFindObserver();
    }
#endif
    unsigned resource=hesCheckRange(hesObserver,probe);

#ifdef HES_QUIET_BOOT
        IOSleep(HesBootPoll::registryMs);
#elif defined(HES_SYSTEM_ROOT)
        IOSleep(1250-100*tries);
#else
        IOSleep(15000-100*tries);
#endif
    unsigned late=hesStorageServices(second);
    IOLog("HES storage registry %x %x\n",early,late);
    for(unsigned i=panelW*1204;i<panelW*1284;i++)screen[i]=0xff101d32;
    hesufs::PoolProbe pools{};
    if(resource==1 && (PAGE_SHIFT==12 || PAGE_SHIFT==14) && hesUfsSamples==3)
        pools.run<hesufs::XnuPages>(hesHciReport[1],[](unsigned pn){return pmap_valid_page(hesufs::cpuPageFor4K(pn,PAGE_SHIFT));});
    hesRow(screen,1204,'A',pools.status,(pools.pages<<16)|(pools.high<<8)|pools.gaps);
    IOLog("HES UFS CPU pools %x %x %x %x\n",pools.status,pools.pages,pools.high,pools.gaps);
    IOLog("HES pmap limits %llx %llx %llx %llx\n",(unsigned long long)vm_first_phys,
        (unsigned long long)vm_last_phys,(unsigned long long)vm_outside_first_phys,
        (unsigned long long)vm_outside_last_phys);
    IOLog("HES UFS peer slot %x smr %x s2cr %x\n",hesPeerSlot,hesPeer[0],hesPeer[1]);
    for(unsigned i=panelW*1416;i<panelW*1496;i++)screen[i]=0xff101d32;

    IOLog("HES queue page classes %x %x\n",hesPageReport[0],hesPageReport[1]);
    unsigned finalSeen=hesFindObserver();
#ifdef HES_QUIET_BOOT
    if(hesObserver && resource==1)
        finalSeen=HesBootPoll::observer(finalSeen,hesFindObserver,[](unsigned ms){IOSleep(ms);},tries);
#endif
    unsigned lateResource=hesCheckRange(hesObserver,finalSeen);
    for(unsigned i=panelW*1310;i<panelW*1390;i++)screen[i]=0xff101d32;
    unsigned client=(resource==1 && lateResource==1)?hesClientCheck(hesObserver):0;
    // Separate allocations. The rehearsal never installs a hardware context.
    hesufs::Check133 check{};
    if(pools.status==1 && pools.pages==28 && client==1){
        hesufs::Rehearsal<hesufs::XnuPages> model(check);
        model.run(true);
    }
    IOLog("HES UFS CPU-only NOP+USB isolation mask %x\n",check.nopMask);
    hesRow(screen,1310,'B',(check.nopMask<<24)|(check.stage<<16)|check.clean,
        (check.verified<<16)|(check.slotsChecked<<8)|check.cleared);
    IOLog("HES UFS private tables %x %x %x %x %x\n",check.stage,check.clean,
        check.verified,check.slotsChecked,check.cleared);
    IOLog("HES UFS client result %x\n",client);
    for(unsigned i=panelW*1628;i<panelW*1708;i++)screen[i]=0xff101d32;
    if(hesUfsSamples==3 && hesOccupancy.samples==2 && check.stage==8)
        hesAuditRoutes(hesGrPage);
    hesRow(screen,1416,'K',(hesOccupancy.samples<<16)|hesOccupancy.failure,hesOccupancy.counts);
    uint32_t releaseCode=0;
    if(PE_parse_boot_argn("rel139",&releaseCode,sizeof(releaseCode)) &&
       (releaseCode&~9u)==0x13900u){
        hesRow(screen,1628,'E',releaseCode,hesSlotWords[1]);
        IOLog("HES SEC cleanup record %x slot3 %x\n",releaseCode,hesSlotWords[0]);
    }else hesRow(screen,1628,'E',hesSlotWords[0],hesSlotWords[1]);
    IOLog("HES UFS route audit %x %x %x %x %x %x\n",hesOccupancy.samples,
        hesOccupancy.failure,hesOccupancy.counts,hesOccupancy.banks[0],
        hesOccupancy.banks[1],hesOccupancy.banks[2]);
    IOLog("HES UFS client check %x routes %x %x\n",client,hesRouteReport[0],hesRouteReport[1]);
    IOLog("HES UFS descriptor %x %x %x\n",tries,resource,lateResource);
    for(unsigned i=panelW*1522;i<panelW*1602;i++)screen[i]=0xff101d32;
    static hesufs::Slot139 localSlot;
    unsigned localResult=0;
#ifdef HES_ACTIVE_BATCH
    hesufs::BatchReport report{};
    report.error=0x26;
#endif
    hesufs::Bank138 cb{};
    if(hesGrPage && hesGrAttr && check.stage==8 && finalSeen==1){
        auto load=[](vm_offset_t a){
            uint32_t v=*reinterpret_cast<volatile uint32_t *>(a);
            __asm__ volatile("dsb sy" ::: "memory");
            return v;
        };
        vm_offset_t bank=0;
        uint64_t pair=0;
        auto readBank=[&](unsigned off,uint32_t &value){
            if(!bank)bank=ml_io_map(gr0Base+cb0+3*4096,4096);
            if(!bank)return false;
            if(off==0x100c)value=load(hesGrAttr+12);
            else if(off==0 || off==0x30 || off==0x58)value=load(bank+off);
            else if(off==0x20 || off==0x28){
                pair=*reinterpret_cast<volatile uint64_t *>(bank+off);
                __asm__ volatile("dsb sy" ::: "memory");
                value=uint32_t(pair);
            }else if(off==0x24 || off==0x2c)value=uint32_t(pair>>32);
            else return false;
            return true;
        };
        auto sample=[&](){
            return hesufs::inspectReleased(hesOccupancy,
                [&](unsigned off){return load(hesGrPage+off);},readBank,releaseCode);
        };
        cb=sample();
        if(cb.stage==8)
            localResult=hesufs::rehearse139<hesufs::XnuPages>(localSlot,releaseCode,cb,sample);
        if(localResult==8 && hesLateHciPage){
            unsigned diff=hesLateHci.compare([&](unsigned off){return load(hesLateHciPage+off);});
            for(unsigned i=panelW*1628;i<panelW*1708;i++)screen[i]=0xff101d32;
#ifdef HES_EXIT_RECORD
            if(!diff){
#ifndef HES_UFS_MCQ
                static unsigned spiOwner;
#endif
                const bool claimed=hesEarlySpi==0x81 && armcpu_spi_claim(297,&spiOwner,true);
                const auto first=armcpu_spi_observe(297);
                const auto post=hesLateHci.compare([&](unsigned off){return load(hesLateHciPage+off);});
                const auto second=armcpu_spi_observe(297);
#ifdef HES_ACTIVE_BATCH
                if(claimed && !post && first==0x81 && second==0x81 && releaseCode==0x13908 &&
                   client==1 && !publish && finalSeen==1 && !hesOccupancy.failure)
                    runBatch(screen,report);
                const bool retain=report.stage && !report.restored;
                const bool released=claimed && !retain && armcpu_spi_claim(297,&spiOwner,false);
#else
                const bool released=claimed && armcpu_spi_claim(297,&spiOwner,false);
#endif
                const unsigned marker=!claimed?0xa6u:released?0xa7u:0xa8u;
                IOLog("HES UFS SPI297 lease %x\n",marker);
                IOLog("HES UFS SPI297 samples %x %x %x HCI %x\n",hesEarlySpi,first,second,post);
                if(!post){
                    hesRow(screen,1628,'E',0x70000000u|hesExitDelta,
                           (marker<<24)|(hesEarlySpi<<16)|(first<<8)|second);
                }else hesRow(screen,1628,'E',0x72000000u|hesExitDelta,post);
            }else hesRow(screen,1628,'E',0x70000000u|hesExitDelta,diff);
#else
            hesRow(screen,1628,'E',0x1390802,diff);
#endif
            IOLog("HES UFS late HCI %x\n",diff);
        }
        IOLog("HES CB3 local lease %x\n",localResult);
    }
    hesRow(screen,1522,'P',(localResult<<24)|(cb.stage<<16)|cb.flags,cb.mode);
    if(cb.stage==6 || (cb.stage==8 && !(localResult==8 && hesLateHciPage))){
        for(unsigned i=panelW*1628;i<panelW*1708;i++)screen[i]=0xff101d32;
        hesRow(screen,1628,'E',cb.attr,cb.fsr);
    }
    IOLog("HES CB3 readback %x %x %x %x %x\n",cb.stage,cb.flags,cb.mode,cb.attr,cb.fsr);
    IOLog("HES UFS observer %x %x %x\n",publish,seen,finalSeen);
    IOLog("HES registry walk %x %x\n",first,second);
    __asm__ volatile("dsb sy" ::: "memory");
#ifdef HES_ACTIVE_BATCH
    batchPanel(screen,report);
    IOLog("HES ACTIVE UFS batch stage %x error %x device %x\n",report.stage,report.error,report.device);
#endif
#ifdef HES_SYSTEM_ROOT
    if(hesRootReady){
#ifdef HES_QUIET_BOOT
        HesBootPoll cachePoll{30000,500};
        for(;;){
#else
        for(unsigned n=0;n<60;n++){
#endif
            if(native_owner_root_accepted==1 && native_owner_cache_stage==6 && !native_owner_cache_status){
#ifdef HES_JOINT_USB
                thread_t usbThread=nullptr;
                if(kernel_thread_start(jointWorker,nullptr,&usbThread)==KERN_SUCCESS)
                    thread_deallocate(usbThread);
#endif
#ifdef HES_DESKTOP
                char summary[96];
                snprintf(summary,sizeof(summary),"SMP secondary=%u Data state=%u GPU start",
                    unsigned(armcpu_smp_running),unsigned(native_data_persist_state));
                hes_record(summary);
#if defined(HES_QUIET_BOOT) && defined(HES_JOINT_USB)
                snprintf(summary,sizeof(summary),"MARK ROOT begin_ms=%u published_ms=%u volumes_ms=%u gpu_ms=%u",
                         hesMediaBegin,hesMediaEnd,hesVolumesEnd,hesBootMs());
                hes_record(summary);
#endif
#ifdef HES_HWSCHED_RENDER
                __atomic_store_n(&hesGccDisplay,uintptr_t(ml_io_map(0x127000,4096)),__ATOMIC_RELEASE);
                hesDisplayReadback(0,0,0,0);
#endif
                hes_adreno840_probe();
                char lastGpu[96]={},lastMetal[4][96]={};
                unsigned lastLoad[8]={};
                unsigned lastWrites=0,lastFailures=0;
#endif
#ifdef HES_QUIET_BOOT
                // USB capture runs independently. Release the scratch surfaces.
                return;
#endif
                // Keep progress visible after launchd's 1900th call, even without EP0.
                // Redraw only changed rows. Stop permanently on the first desktop frame.
                unsigned old[10]={};
                char previous[96]={};
                for(unsigned tick=1;tick<=1200;tick++){
                    IOSleep(2000);
                    if(__atomic_load_n(&hesDesktopFrame,__ATOMIC_ACQUIRE) ||
                       __atomic_load_n(&hes_message_ready,__ATOMIC_ACQUIRE))return;
                    char gui[96]={};
                    snprintf(gui,sizeof(gui),"WS EXITS %u CLIENT %u PID %d TYPE %x RC %x",
                        __atomic_load_n(&hes_ws_count,__ATOMIC_RELAXED),native_legacy_client_calls,
                        native_legacy_client_pid,native_legacy_client_type,unsigned(native_legacy_client_status));
                    if(tick==1 || memcmp(previous,gui,sizeof(gui))){
                        hesGuiText(screen,490,gui);
                        memcpy(previous,gui,sizeof(gui));
                    }
                    if(__atomic_load_n(&hes_ws_state,__ATOMIC_ACQUIRE)==2){
                        hesGuiText(screen,600,hes_ws_line);
                        __atomic_store_n(&hes_ws_state,3,__ATOMIC_RELEASE);
                    }
#ifdef HES_DESKTOP
                    unsigned load[8];
                    if(__atomic_load_n(&hes_loader_state,__ATOMIC_ACQUIRE)==2){
                        hesGuiText(screen,90,hes_loader_result);
                        __atomic_store_n(&hes_loader_state,3,__ATOMIC_RELEASE);
                    }
                    for(unsigned j=0;j<8;j++)
                        load[j]=__atomic_load_n(&hes_load_status[j],__ATOMIC_RELAXED);
                    unsigned writes=unsigned(__atomic_load_n(&native_ram_block_writes,__ATOMIC_RELAXED));
                    unsigned failures=unsigned(__atomic_load_n(&native_ram_block_failures,__ATOMIC_RELAXED));
                    if(tick==1 || writes!=lastWrites || failures!=lastFailures || memcmp(load,lastLoad,sizeof(load))){
                        char line[96]={};
                        snprintf(line,sizeof(line),"AUTH OK %X MASK %X MISS %X LINK %X ERR %X",
                            load[0],load[1],load[2],load[6],load[7]);
                        hesGuiText(screen,190,line);
                        snprintf(line,sizeof(line),"FIRST %X LAST %X IO %X RAM W %u FAIL %u",load[3],load[4],load[5],writes,failures);
                        hesGuiText(screen,290,line);
                        lastWrites=writes;
                        lastFailures=failures;
                        memcpy(lastLoad,load,sizeof(load));
                    }
#ifdef HES_HWSCHED_RENDER
                    const char *failure=hesGmuStopText();
                    if(failure && memcmp(lastMetal[3],failure,96)){
                        hesGuiText(screen,390,failure);
                        memcpy(lastMetal[3],failure,96);
                        if(const char *seq=hesGmuSequence())hesGuiText(screen,1110,seq);
                    }
#endif
                    if(__atomic_load_n(&hes_metal_stage,__ATOMIC_ACQUIRE)==5){
                        char rows[4][96]={};
                        hesMetalSnapshot(rows[0],rows[1],rows[2],rows[3]);
                        for(unsigned k=0;k<4;k++)if(memcmp(rows[k],lastMetal[k],96)){
#ifdef HES_HWSCHED_RENDER
                            if(failure && (k==3 || (k==0 && hesGmuSequence())))continue;
#endif
                            hesGuiText(screen,k==3 ? 390 : 1110+100*k,rows[k]);
                            hes_record(rows[k]);
                            memcpy(lastMetal[k],rows[k],96);
                        }
                    }
                    if(!__atomic_load_n(&hes_ws_abort_state,__ATOMIC_ACQUIRE)){
                        char gpu[96]={};
                        unsigned stage=__atomic_load_n(&hes_metal_stage,__ATOMIC_ACQUIRE);
                        snprintf(gpu,sizeof(gpu),"GPU STEP %u METAL %u RC %X APP %u WS %u ERR %u ADDON %d FAIL %d",
                            __atomic_load_n(&hes_gpu_step,__ATOMIC_ACQUIRE),stage,
                            __atomic_load_n(&hes_metal_rc,__ATOMIC_RELAXED),
                            __atomic_load_n(&hes_gpu_clients,__ATOMIC_RELAXED),
                            __atomic_load_n(&hes_ws_submit_ok,__ATOMIC_RELAXED),
                            __atomic_load_n(&hes_ws_submit_fail,__ATOMIC_RELAXED),
                            native_gpu_addon_files,native_gpu_addon_failed);
                        if(memcmp(lastGpu,gpu,sizeof(gpu))){
                            hesGuiText(screen,710,gpu);
                            memcpy(lastGpu,gpu,sizeof(gpu));
                        }
                    }
#endif
                    if(__atomic_load_n(&hes_ws_abort_state,__ATOMIC_ACQUIRE)==2){
                        hesGuiText(screen,710,hes_ws_abort);
                        __atomic_store_n(&hes_ws_abort_state,3,__ATOMIC_RELEASE);
                    }
                    if(__atomic_load_n(&hes_ws_trace_state,__ATOMIC_ACQUIRE)==2){
                        for(unsigned j=0;j<3;j++)hesGuiText(screen,810+j*96,hes_ws_trace[j]);
                        __atomic_store_n(&hes_ws_trace_state,3,__ATOMIC_RELEASE);
                    }
                    unsigned usb=~0u;
#ifdef HES_JOINT_USB
                    usb=__atomic_load_n(&hesUsbExit,__ATOMIC_ACQUIRE);
#endif
                    unsigned state[]={
                        tick,usb,
                        __atomic_load_n(&hes_gui_events,__ATOMIC_RELAXED),native_legacy_swap_accepted_count,
                        native_legacy_swap_rejected_count,unsigned(native_legacy_transfer_status),
                        __atomic_load_n(&storageReads,__ATOMIC_RELAXED),__atomic_load_n(&storageFail,__ATOMIC_RELAXED),
                        __atomic_load_n(&hes_pid1_seq,__ATOMIC_RELAXED),__atomic_load_n(&hes_pid1_code,__ATOMIC_RELAXED)
                    };
                    unsigned firstRow=0;
#ifdef HES_DESKTOP
                    // GPU rows end at y=1401. Keep the heartbeat and swap counters below them.
                    if(__atomic_load_n(&hes_metal_stage,__ATOMIC_ACQUIRE)==5){
                        char progress[96]={};
                        uint64_t routes=__atomic_load_n(&hesRouteTicks,__ATOMIC_RELAXED);
                        uint64_t busy=__atomic_load_n(&hesBusyTicks,__ATOMIC_RELAXED);
                        unsigned commands=__atomic_load_n(&hesReadOps,__ATOMIC_RELAXED);
                        uint64_t hz;
                        __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(hz));
                        unsigned us=(hz && commands) ? unsigned((busy/commands)*1000000/hz) : 0;
                        snprintf(progress,sizeof(progress),"T %u USB %X GUI %u SWAP %u REJECT %u RC %X US %u GR %u",
                            state[0],state[1],state[2],state[3],state[4],state[5],
                            us,busy ? unsigned(routes*100/busy) : 0);
                        hesGuiText(screen,1416,progress);
                        firstRow=3;
                    }
#ifdef HES_HWSCHED_RENDER
                    else {
                        char progress[96]={};
                        snprintf(progress,sizeof progress,"T %u USB %X GMU DONE %u GUI %u SWAP %u",
                            tick,usb,hesGmuRetiredFence(),state[2],state[3]);
                        hesGuiText(screen,1204,progress);
                        firstRow=1;
                    }
#endif
#endif
                    for(unsigned i=firstRow;i<5;i++){
                        unsigned j=i*2,y=1204+i*106;
                        if(tick>1 && old[j]==state[j] && old[j+1]==state[j+1])continue;
                        if(__atomic_load_n(&hesDesktopFrame,__ATOMIC_ACQUIRE))return;
                        for(unsigned k=panelW*y;k<panelW*(y+80);k++)screen[k]=0xff101d32;
                        hesRow(screen,y,"ABCPE"[i],state[j],state[j+1]);
                        old[j]=state[j];old[j+1]=state[j+1];
                    }
                }
                return;
            }
#ifdef HES_QUIET_BOOT
            if(!cachePoll.left)break;
            IOSleep(cachePoll.delay());
#else
            IOSleep(500);
            for(unsigned i=panelW*1310;i<panelW*1500;i++)screen[i]=0xff101d32;
            hesRow(screen,1310,'B',native_owner_root_accepted,native_owner_root_decision);
            hesRow(screen,1416,'C',native_owner_cache_stage,native_owner_cache_status);
#endif
        }
    }
#endif
#ifdef HES_SYSTEM_ROOT
    if(hesRootReady){
        hes_record("HES root ready: diagnostic reset suppressed");
        return;
    }
#endif
    hesReason146(screen);
}
#endif
