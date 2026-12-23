#pragma once
#include "../ufs/context-io.h"
#include "../ufs/tlb.h"
#include "../ufs/routes.h"

namespace hesusb {
// The provider holds the exclusive stream, slot, bank and ASID lock for
// the entire session, including retries. No ownership inferred from MMIO.
template<class Provider> class UsbBank243 : private hesufs::ContextIO {
    Provider &p;
    volatile uint32_t *gr;
    uintptr_t id;
    uint64_t gen,root=0;
    hesufs::Inventory inv{};
    uint32_t old2=0,oldMA=0,oldMB=0,oldAttr=0,tcr2=0;
    bool bound=false,dirty=false,live=false;
    static constexpr uint64_t tag=3ULL<<48;
    static constexpr unsigned smr=515,s2cr=771;
    static void barrier(){
#if defined(__aarch64__)
        __asm__ volatile("dsb sy" ::: "memory");
#else
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
#endif
    }
    bool route(bool on){
        barrier();
        auto read=[&](unsigned off){return gr[off/4];};
        // Attach and detach take full snapshots. While the lease is live
        // compare all 116 slots against the original active snapshot instead
        // of silently replacing it on each EP0 parameter access.
        auto r=on && inv.match[3]==0x80000040 ?
#ifdef HES_TOUCH_GPI
            hesUsbGpiAudit(inv,read)
#else
            inv.comparePinned(read)
#endif
            : inv.inspect(read,true);
        if(r.errors || r.changed || r.bankZero!=1 || r.ufsMatches!=1 || r.ufsRoute)return false;
        for(unsigned i=0;i<116;i++)
            if(i!=3 && (inv.match[i]>>31) && (inv.route[i]&0x300ff)==3)return false;
        return on ? r.distinct(0) && r.usbRoute==3 && gr[smr]==0x80000040 && gr[s2cr]==3 :
            !r.usbMatches && gr[smr]==0x40 && gr[s2cr]==0x20003;
    }
    bool configured(){
        return readGr1(12)==0x1f300 && readGr1(0x80c)==1 && contextRead(0x10)==tcr2 &&
            contextRead(0x30)==0x803518 && readContext64(0x20)==(tag|root) &&
            readContext64(0x28)==tag && contextRead(0x38)==0xf404ff44 && !contextRead(0x3c);
    }
public:
    UsbBank243(Provider &provider,volatile uint32_t *g,volatile uint32_t *a,volatile uint32_t *c)
        :p(provider),gr(g),id(p.owner()),gen(p.epoch()){
        bound=g && g!=a && g!=c && !(uintptr_t(g)&4095) && bindPages(3,a,c);
    }
    uintptr_t owner()const{return id;}
    uint64_t epoch()const{return gen;}
    bool held(uintptr_t who,uint64_t e){
        return bound && id && gen && who==id && e==gen && p.held(id,gen,3,0x40,3,3);
    }
    bool available(uintptr_t who,uint64_t e,uint64_t pa){
        return held(who,e) && p.available(id,gen,pa);
    }
private:
    template<class IO> friend bool hesufs::syncAsid(IO &,unsigned);
    using ContextIO::contextRead;
    using ContextIO::contextWrite;
    bool contextOwned(unsigned asid){
        return asid==3 && held(id,gen) && gr[smr]==0x40 && gr[s2cr]==0x20003;
    }
    bool waitUs(unsigned n){return p.waitUs(n);}
public:
    bool current(uintptr_t who,uint64_t e,uint64_t pa){
        return live && pa==root && held(who,e) && route(true) && configured() &&
            validControl(observed) && contextRead(0)==observed && !(faultStatus()&~0x600u);
    }
    // Dedicated polled S1 context. Request the Linux S1 attributes but
    // no IRQ or stalled faults. Never relax M, CFRE or little endian.
    static constexpr unsigned request=0x1027;
    static constexpr bool validControl(unsigned v){
        return v==0x21 || v==0x27 || v==0x1021 || v==request;
    }
    unsigned step=0,observed=0,second=0;
    bool attach(uintptr_t who,uint64_t e,uint64_t pa){
        step=1;
        if(root || !held(who,e) || !p.halted() || !route(false) || contextRead(0)!=0xe0 ||
           readGr1(12)!=0x100ff || contextRead(0x30) || readContext64(0x20) ||
           readContext64(0x28) || faultStatus()!=0x400 || contextRead(0x7f4) ||
           !publishTables(pa))return false;
        old2=contextRead(0x10);oldMA=contextRead(0x38);oldMB=contextRead(0x3c);
        oldAttr=readGr1(0x80c);
        if(old2==~0u || oldMA==~0u || oldMB==~0u || oldAttr==~0u || !contextOwned(3))return false;
        step=2;root=pa;dirty=true;
        writeGr1(0x80c,1);writeGr1(12,0x1f300);
        contextWrite(0x10,0x38011);contextWrite(0x30,0x803518);
        writeContext64(0x20,tag|root);writeContext64(0x28,tag);
        contextWrite(0x38,0xf404ff44);contextWrite(0x3c,0);
        tcr2=contextRead(0x10);
        if((tcr2!=0x38011 && !(old2==0x60 && tcr2==0x38071)) ||
           !configured() || !hesufs::syncAsid(*this,3) || !p.halted())return false;
        step=0x30;contextWrite(0,request);
        observed=contextRead(0);second=contextRead(0);
        if(!validControl(observed) || observed!=second)return false;
        step=0x31;if(!configured())return false;
        step=0x32;if(!route(false))return false;
        step=0x33;if(!held(id,gen))return false;
        step=0x34;if((faultStatus()&~0x600u) || !p.halted())return false;
#ifdef HES_JOINT_USB
        JointTransition lock;
        if(jointCb || !diskIO.held())return false;
#endif
        step=4;gr[s2cr]=3;barrier();
        if(gr[s2cr]!=3 || gr[smr]!=0x40)return false;
        gr[smr]=0x80000040;barrier();
        step=5;live=true;
#ifdef HES_JOINT_USB
        if(!current(id,gen,root))return false;
        jointInventory=hesOccupancy.inv;
        jointInventory.match[3]=0x80000040;
        jointInventory.route[3]=3;
        jointControl=observed;
        jointLo=uint32_t(root);
        jointHi=uint32_t((tag|root)>>32);
        jointCb=jointMapped;
        return jointCb && diskIO.held();
#else
        return current(id,gen,root);
#endif
    }
    bool ack(uintptr_t who,uint64_t e,unsigned n){
        return n==4 && current(who,e,root) && p.ack(id,gen,n);
    }
    bool haltDetachInvalidate(uintptr_t who,uint64_t e,uint64_t pa){
        if(!dirty)return !root;
        if(pa!=root || !held(who,e) || !p.halt() || !p.halted() || !held(who,e))return false;
#ifdef HES_JOINT_USB
        JointTransition lock;
        jointCb=nullptr;
#endif
        if(gr[smr]==0x80000040 && gr[s2cr]==3 && live){gr[smr]=0x40;barrier();}
        if(gr[smr]!=0x40)return false;
        live=false;
        if(gr[s2cr]==3){gr[s2cr]=0x20003;barrier();}
        if(!route(false) || !contextOwned(3) || contextRead(0x7f4) || !hesufs::syncAsid(*this,3))return false;
        contextWrite(0,0xe0);
        if(contextRead(0)!=0xe0)return false;
        writeContext64(0x20,0);writeContext64(0x28,0);
        contextWrite(0x30,0);contextWrite(0x10,old2);
        contextWrite(0x38,oldMA);contextWrite(0x3c,oldMB);
        writeGr1(12,0x100ff);writeGr1(0x80c,oldAttr);
        if(readContext64(0x20) || readContext64(0x28) || contextRead(0x30) ||
           contextRead(0x10)!=old2 || contextRead(0x38)!=oldMA || contextRead(0x3c)!=oldMB ||
           readGr1(12)!=0x100ff || readGr1(0x80c)!=oldAttr || !contextOwned(3))return false;
        dirty=false;return true;
    }
};
}

#include "xdci_setup243.h"
#include "../ufs/platform192.h"
namespace hesusb {
// Caller owns DWC3 and its interrupt consumer under the same platform
// lock. Only use an empty ring on a stopped controller. Never adopt a
// native XDCI event address or acknowledge another consumer's batch.
class SetupPort243 {
    hesufs::Registry &r;
    const uintptr_t instance,id;
    const uint64_t generation;
    hesufs::Platform192::Held verify;
    volatile uint32_t *d;
    bool (*delay)(unsigned);
    bool armed=false;
    static void fence(){
#if defined(__aarch64__)
        __asm__ volatile("dsb sy" ::: "memory");
#else
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
#endif
    }
    bool owns(){return held(id,generation,3,64,3,3);}
    bool ring(){
        return armed && d[256]==XdciSetup243::io.events && !d[257] && d[258]==0x80001000;
    }
public:
    SetupPort243(hesufs::Registry &registry,uintptr_t domain,uint64_t epoch,
                 hesufs::Platform192::Held check,volatile uint32_t *dwc,bool (*wait)(unsigned))
        :r(registry),instance(r.instance),id(domain),generation(epoch),verify(check),d(dwc),delay(wait){}
    SetupPort243(const SetupPort243&)=delete;
    uintptr_t owner(){return id;}
    uint64_t epoch(){return generation;}
    bool held(uintptr_t who,uint64_t e,unsigned slot,unsigned sid,unsigned cb,unsigned asid){
        return d && !(uintptr_t(d)&4095) && delay && verify && instance && id && generation &&
            who==id && e==generation && slot==3 && sid==64 && cb==3 && asid==3 &&
            r.instance==instance && r.exclusive && r.coherent && !r.usbQuarantined &&
            r.usbBank==3 && !r.freePages[3] && r.usb.provider==instance && r.usb.sid==64 &&
            r.ufs.active!=id && r.ufs.defaultDomain!=id && r.mask>=hesufs::Usb152::lastUsbByte &&
            verify(instance,id,e,slot,sid,cb,asid) && d[72]==0x33313130;
    }
    bool available(uintptr_t who,uint64_t e,uint64_t pa){
        return who==id && e==generation && owns() && r.pageAvailable && r.pageAvailable(id,pa);
    }
    bool waitUs(unsigned n){return owns() && delay(n);}
    bool halted(){
        return owns() && !(d[449]&0xc0000000) && (d[451]&(1u<<22)) &&
            !(d[515]&0x400) && !(d[519]&0x400) && !d[259] &&
            (armed ? ring() : (!d[256] && !d[257] && !d[258]));
    }
    bool arm(){
        if(armed || !halted() || d[450] || d[456])return false;
        armed=true;
        d[256]=XdciSetup243::io.events;fence();
        d[258]=0x80001000;fence();
        return halted();
    }
    unsigned pending(){
        if(!owns() || !ring())return ~0u;
        unsigned count=d[259];fence();return count;
    }
    bool ack(uintptr_t who,uint64_t e,unsigned n){
        if(who!=id || e!=generation || n!=4 || pending()!=4)return false;
        d[259]=4;fence();return true;
    }
    bool consume(unsigned count){
        if(!count || (count&3) || count>4096)return false;
        auto n=pending();
        if(n<count || n>4096 || (n&3))return false;
        fence();d[259]=count;fence();return true;
    }
    bool halt(){
        if(!owns())return false;
        if(!armed)return halted();
        if(!ring() || (d[449]&0x40000000))return false;
        d[449]=d[449]&0x7fffffff;fence();
        for(unsigned i=0;i<1000;i++){
            auto n=pending();
            if(n && !consume(n))return false;
            if(halted()){
                d[450]=0;d[456]=0;fence();
                d[258]=0;fence();d[256]=0;fence();
                armed=false;return halted();
            }
            if(!waitUs(10))return false;
        }
        return false;
    }
};
}

namespace hesusb {
// Persistent storage owned by the platform. Keep the external grant across
// callbacks. On teardown failure retry close on this same object.
template<class Kernel> class SetupSession243 {
    using Gate=hesufs::Usb152;
    using Transfer=XdciSetup243;
    hesufs::Registry &r;
    volatile uint32_t *g,*a,*c;
    hesufs::Platform192::Held verify;
    uintptr_t instance,id;
    uint64_t gen;
    Gate::Handoff h;
    SetupPort243 port;
    UsbBank243<SetupPort243> bank;
    SetupDomain243<Kernel> dma;
    bool attempted=false,reserved=false,ready=false,stopped=false;
    bool authorized(){
        return id && gen && instance && r.instance==instance && r.gr0==g && r.gr1==a &&
            verify && verify(instance,id,gen,3,64,3,3);
    }
public:
    SetupSession243(hesufs::Registry &registry,uintptr_t owner,uint64_t epoch,
                    hesufs::Platform192::Held held,Gate::Handoff handoff,
                    volatile uint32_t *dwc,bool (*delay)(unsigned))
        :r(registry),g(r.gr0),a(r.gr1),c(r.freePages[3]),verify(held),
         instance(r.instance),id(owner),gen(epoch),h(handoff),
         port(r,id,gen,verify,dwc,delay),bank(port,g,a,c){}
    SetupSession243(const SetupSession243&)=delete;
    bool open(Transfer::Descriptor &native,Transfer::Addresses &out){
        out={};
        if(attempted || !authorized() || !c || r.freePages[3]!=c ||
           Gate::missing(r,c) || r.ufs.active==id || r.ufs.defaultDomain==id)return false;
        attempted=true;
        if(Gate::reserve(r,h,[&](){return authorized() && port.halted();})!=Gate::complete ||
           !authorized() || Gate::missing(r,c))return false;
        r.freePages[3]=nullptr;r.usbBank=3;reserved=true;
        Transfer::Addresses staged{};
        if(!dma.start(bank,native,staged) || !port.arm()){
            close();return false;
        }
        out=staged;ready=true;return true;
    }
    bool finish(Transfer::Descriptor &native,uint8_t (&packet)[8]){
        return ready && authorized() && dma.finish(bank,port.pending(),native,packet);
    }
    template<class Run> unsigned control(Run run){
        if(!ready || !authorized() || !port.halted())return 0;
        ready=false;
        return dma.control(bank,[&](auto *ring,auto &page,auto check){
            return run(port,ring,page,check);
        });
    }
    unsigned progress()const{return bank.step;}
    unsigned controlRead(bool again)const{return again?bank.second:bank.observed;}
    bool needsClose()const{return reserved;}
    bool close(){
        ready=false;
        if(!reserved)return !r.usbQuarantined;
        if(!authorized() || r.usbBank!=3 || r.freePages[3] || (!stopped && !dma.stop(bank)))return false;
        stopped=true;
        if(!authorized() || !port.halted()){r.usbQuarantined=true;return false;}
        r.quiescent=true;r.usbBank=~0u;r.freePages[3]=c;reserved=false;
        if(Gate::reserve(r,h,[&](){return authorized();})!=Gate::complete){
            r.usbQuarantined=true;return false;
        }
        return true;
    }
};
}

#include "command163.h"
namespace hesusb {
// Keep the first enumeration alive while the host decides whether to
// configure it. Neither a repeated SET_ADDRESS nor a reset extends the
// allowance. No diagnostic payload is exposed before SET_CONFIGURATION.
struct ControlDeadline243 {
    unsigned limit=40000;
    bool addressed=false,configured=false;
    void observe(unsigned elapsed,unsigned address,unsigned config){
        if(config && !configured){
            configured=true;
            limit=elapsed+2400000;
        }else if(address && !addressed && !configured){
            addressed=true;
            limit=elapsed+40000;
        }
    }
    bool canSleep(unsigned elapsed,unsigned stage)const{
        return configured || addressed || (stage==10 && elapsed>=32000);
    }
};
// A DISCONNECT or RESET after enumeration poisons the old command queue.
// Keep the same private DMA lease, but discard its contents only after
// acknowledged halt, device soft reset and a second ownership check.
template<class Port,class Current,class Reset>
unsigned restartStream243(unsigned stage,unsigned event,unsigned delivered,unsigned retries,
        Port &port,Current current,Reset reset,volatile uint32_t *ring,Trb162::Page &page){
    // On the very first RUN only, allow one reconnect after a silent
    // timeout. No SETUP has been posted and the event ring must be empty.
    if(stage==10){
        if(event || delivered || retries || page.ctrl || port.pending()!=0)return stage;
    }else if(stage!=14 || !delivered || retries>=2 ||
             ((event&0xfff)!=1u && (event&0xfff)!=0x101u))return stage;
    if(!current() || !port.halt() || !port.halted())return 0x71;
    if(!current() || !reset() || !current() || !port.halted())return 0x72;
    for(unsigned i=0;i<1024;++i)ring[i]=0;
    page.lo=0;page.hi=0;page.size=0;
    for(auto &b:page.bytes)b=0;
    __atomic_store_n(&page.ctrl,0u,__ATOMIC_RELEASE);
    if(!current() || !port.arm() || !current())return 0x73;
    return 0;
}

// Polling control endpoint for the pre-publication diagnostic boot only.
// Both physical endpoints share one TRB. No other endpoint is enabled.
template<class Current> struct ControlPort243 {
    volatile uint32_t *d;
    SetupPort243 &port;
    Trb162::Page &transfer;
    Current current;
    Report154 &report;
    volatile uint32_t *cb;
    unsigned boot;
    unsigned delivered=0;
#ifdef HES_JOINT_USB
    unsigned panicStart=~0u, logId=0, logPart=0, preparedSeq=~0u;
    bool pendingReported=false;
    char logLine[96]{};
#endif
    uint16_t vid=0x1209,pid=1;
    static void sync(){
#if defined(__aarch64__)
        __asm__ volatile("dsb sy" ::: "memory");
#else
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
#endif
    }
    bool readCmd(unsigned ep,uint32_t &v){
        if(ep>1 || !current())return false;
        sync();v=d[515+ep*4];sync();return true;
    }
    bool writeParam(unsigned ep,unsigned i,uint32_t v){
        if(ep>1 || i>2 || !current())return false;
        d[514+ep*4-i]=v;sync();return true;
    }
    bool writeCmd(unsigned ep,uint32_t op){
        if(ep>1 || !current() || (d[515+ep*4]&0x400))return false;
        sync();d[515+ep*4]=op;sync();return true;
    }
    void waitOneUs(){port.waitUs(1);}
    bool command(unsigned ep,unsigned op,unsigned p0,unsigned p1){
        if(!writeParam(ep,0,p0) || !writeParam(ep,1,p1) ||
           !writeParam(ep,2,0) || !writeCmd(ep,0x400|op))return false;
        for(unsigned i=0;i<100;i++){
            uint32_t v;
            if(!readCmd(ep,v) || v==~0u)return false;
            if(!(v&0x400))return (v&0xf00f)==op;
            waitOneUs();
        }
        return false;
    }
    unsigned lastEvent=0,nextTick=0;
    unsigned run(volatile uint32_t *ring,Command163 &queue){
        if(!port.halted() || !current() || d[456] || d[450] || (d[448]&0x3f8))return 1;
        // USB2 control transfers, 64 byte max packet, one resource per EP.
        d[448]=d[448]&~7u;sync();
        if(d[448]&7)return 2;
        d[450]=7;sync();
        if(d[450]!=7 || !command(0,9,0,0))return 3;
        for(unsigned ep=0;ep<2;ep++){
            if(!command(ep,1,64<<3,(ep<<25)|0x500))return 4+ep*2;
            if(!command(ep,2,1,0))return 5+ep*2;
        }
        if(!port.halted() || !current())return 8;
        d[456]=3;sync();
        if(d[456]!=3)return 9;
        d[449]=d[449]|0x80000000u;sync();
        EventRing events;
        Control160 ctrl;
        unsigned stage=10;
        bool connected=false;
#ifdef HES_JOINT_USB
        ControlDeadline243 deadline;
        const auto &limit=deadline.limit;
#else
        unsigned limit=40000;
#endif
        for(unsigned elapsed=0;elapsed<limit;elapsed++){
            const unsigned tick=nextTick++;
            auto n=port.pending();
            if(!n){
                if(!(tick&127) && !current())return 12;
#ifdef HES_JOINT_USB
                if(deadline.canSleep(elapsed,stage)){IOSleep(1);continue;}
#endif
                if(!port.waitUs(50))return 11;
                continue;
            }
            if(!current())return 12;
            auto start=events.position()/4;
            EventRing::Batch batch{};
            if(events.poll(ring,n,batch,[](unsigned){return true;})!=EventRing::consumed)return 13;
            for(unsigned i=0;i<batch.words;i++){
                unsigned w=ring[(start+i)%1024];lastEvent=w;
                if(w&1){
                    unsigned kind=(w>>8)&15;
                    if(kind<2){
                        if(!queue.cancel())return 14;
                        ctrl.reset();connected=false;stage=15;
                    }else if(kind==2){
                        if(connected || (d[451]&7)>1)return 16;
                        if(!queue.connect(*this))return 0x20+queue.error;
                        connected=true;stage=17;
                    }
                    continue;
                }
                bool done=false;
                // Snapshot before SETUP consumption. Only the fixed vendor IN
                // request can copy this record into an outgoing data TRB.
                if(ctrl.config && (w&0x13ff)==0x40
#ifdef HES_JOINT_USB
                    // Both SETUP and status OUT can match. Reuse the fragment until EP0 acknowledges it.
                    && preparedSeq!=delivered
#endif
                ){
#ifdef HES_JOINT_USB
                    preparedSeq=delivered;
#endif
                    sync();
                    uint32_t live[10]={0xe6000243u,delivered,tick,boot,cb[0],cb[22],
                        d[451],queue.firstOut,queue.lastCommand,(ctrl.address<<8)|ctrl.config};
#ifdef HES_JOINT_USB
                    live[0]=0xda000243;
                    live[9]|=__atomic_load_n(&hes_gui_events,__ATOMIC_RELAXED)<<16;
#ifdef HES_DESKTOP
                    if(__atomic_load_n(&hes_gpu_clients,__ATOMIC_RELAXED))live[9]|=1u<<30;
#endif
                    live[3]=__atomic_load_n(&hes_pid1_seq,__ATOMIC_RELAXED);
                    live[4]=__atomic_load_n(&storageReads,__ATOMIC_RELAXED);
                    live[5]=__atomic_load_n(&storageLast,__ATOMIC_RELAXED);
                    live[6]=__atomic_load_n(&storageFail,__ATOMIC_RELAXED);
                    live[7]=(__atomic_load_n(&hes_pid1_code,__ATOMIC_RELAXED)<<16) |
                        (__atomic_load_n(&hes_pid1_fcntl,__ATOMIC_RELAXED)&65535);
                    live[8]=cb[22];
                    bool panicking=__atomic_load_n(&hes_message_ready,__ATOMIC_ACQUIRE);
                    if(panicking && panicStart==~0u)panicStart=delivered;
                    // Send a complete panic first, then alternate repeats with queued exit details.
                    unsigned phase=(delivered-panicStart)%34;
                    if(panicking && phase<17){

                        unsigned part=(delivered-panicStart)%17;
                        live[0]=0xdb000243;
                        live[3]=part;
                        for(unsigned j=0;j<6;j++){
                            unsigned word=0;
                            for(unsigned k=0;k<4;k++){
                                unsigned off=part*24+j*4+k;
                                word=(word<<8)|(off<391?(unsigned char)hes_first_message[off]:0);
                            }
                            live[4+j]=word;
                        }
#ifdef HES_SYSTEM_ROOT
#ifdef HES_DESKTOP
#ifdef HES_STORE_PROBE
                    }else if(!panicking && (delivered&127)==88 &&
                             __atomic_load_n(&hes_dock_snapshot[0],__ATOMIC_RELAXED)){
                        live[0]=0xe9000243;
                        for(unsigned j=0;j<7;j++)
                            live[3+j]=__atomic_load_n(&hes_dock_snapshot[j],__ATOMIC_RELAXED);
                    }else if(!panicking && (delivered&63)==24){
                        live[0]=0xe5000243;
                        for(unsigned j=0;j<6;j++)
                            live[3+j]=__atomic_load_n(&hes_persona_snapshot[j],__ATOMIC_RELAXED);
                        live[9]=__atomic_load_n(&hes_drops,__ATOMIC_RELAXED);
#endif
                    }else if(!panicking && (delivered&31)==16){
                        live[0]=0xe4000243;
                        live[3]=__atomic_load_n(&armcpu_smp_running,__ATOMIC_RELAXED);
                        live[4]=(__atomic_load_n(&hes_store_check,__ATOMIC_ACQUIRE)<<16) |
                            __atomic_load_n(&native_data_persist_state,__ATOMIC_RELAXED);
                        live[5]=unsigned(__atomic_load_n(&native_data_persist_writes,__ATOMIC_RELAXED));
                        live[6]=unsigned(__atomic_load_n(&native_data_persist_syncs,__ATOMIC_RELAXED));
                        live[7]=unsigned(__atomic_load_n(&native_data_persist_errors,__ATOMIC_RELAXED));
                        live[8]=__atomic_load_n(&hes_gpu_clients,__ATOMIC_RELAXED);
                        live[9]=__atomic_load_n(&hes_gpu_busy_pct,__ATOMIC_RELAXED);
#endif
#ifdef HES_UFS_MCQ
#ifdef HES_QUIET_BOOT
#ifdef HES_UFS_WIDE
                    }else if(!panicking && (delivered&127)==4 &&
                             __atomic_load_n(&hes_preempt_first[0],__ATOMIC_ACQUIRE)){
                        // The first observation is immutable after the net duration
                        // is published. Do not consume a slot on quiet boots.
                        live[0]=0xf8000243;
                        live[3]=__atomic_load_n(&hes_preempt_slow,__ATOMIC_RELAXED);
                        for(unsigned j=0;j<6;j++)live[4+j]=__atomic_load_n(hes_preempt_first+j,__ATOMIC_RELAXED);
#ifdef HES_UFS_S1
                    }else if(!panicking && (delivered&127)==28){
                        live[0]=0xf7000243;
                        for(unsigned j=0;j<7;j++)live[3+j]=__atomic_load_n(hesUfsViews+j,__ATOMIC_RELAXED);
#endif
                    }else if(!panicking && (delivered&127)==44){
                        live[0]=0xf6000243;
                        live[3]=__atomic_load_n(&hes_irq_slow,__ATOMIC_ACQUIRE);
                        uint64_t peak=__atomic_load_n(&hes_irq_peak,__ATOMIC_RELAXED);
                        live[4]=unsigned(peak>>32);
                        live[5]=unsigned(peak);
                        uint64_t hz;
                        __asm__ volatile("mrs %0, cntfrq_el0":"=r"(hz));
                        for(unsigned j=0;j<4;j++){
                            auto cost=__atomic_load_n(hesUfsDomain.cost+j,__ATOMIC_RELAXED);
                            live[6+j]=hz?unsigned(cost*1000/hz):~0u;
                        }
                    }else if(!panicking && (delivered&127)==60){
                        live[0]=0xf5000243;
                        for(unsigned j=0;j<7;j++)live[3+j]=__atomic_load_n(hesClientKinds+j,__ATOMIC_RELAXED);
                    }else if(!panicking && (delivered&127)==92){
                        live[0]=0xf4000243;
                        for(unsigned j=0;j<7;j++)
                            live[3+j]=__atomic_load_n(hesUfsDomain.s1.stats+j,__ATOMIC_ACQUIRE);
                    }else if(!panicking && (delivered&127)==124){
                        live[0]=0xf3000243;
                        for(unsigned j=0;j<7;j++)
                            live[3+j]=__atomic_load_n(hesRscStats+j,__ATOMIC_ACQUIRE);
                    }else if(!panicking && (delivered&127)==116){
                        live[0]=0xf2000243;
                        for(unsigned j=0;j<7;j++)
                            live[3+j]=__atomic_load_n(canoeIO.latency.stats+j,__ATOMIC_RELAXED);
                    }else if(!panicking && (delivered&127)==100){
                        live[0]=0xf1000243;
                        for(unsigned j=0;j<7;j++)
                            live[3+j]=__atomic_load_n(hesPerf.stats+j,__ATOMIC_ACQUIRE);
                    }else if(!panicking && (delivered&127)==84){
                        live[0]=0xf0000243;
                        for(unsigned j=0;j<7;j++)
                            live[3+j]=__atomic_load_n(hesBcmPlan+j,__ATOMIC_ACQUIRE);
                    }else if(!panicking && (delivered&127)==68){
                        live[0]=0xef000243;
                        live[3]=__atomic_load_n(&hesScatterPages,__ATOMIC_RELAXED);
                        for(unsigned j=0;j<3;j++)
                            live[4+j]=__atomic_load_n(hesReadClasses+j,__ATOMIC_RELAXED);
                        for(unsigned j=0;j<3;j++)
                            live[7+j]=__atomic_load_n(dispatchIO.queueReport+j,__ATOMIC_RELAXED);
                    }else if(!panicking && (delivered&127)==76){
                        live[0]=0xee000243;
                        for(unsigned j=0;j<7;j++)
                            live[3+j]=__atomic_load_n(hesClientStats+j,__ATOMIC_RELAXED);
                    }else if(!panicking && (delivered&127)==108){
                        live[0]=0xed000243;
                        for(unsigned j=0;j<7;j++)
                            live[3+j]=__atomic_load_n(hesAheadStats+j,__ATOMIC_RELAXED);
                    }else if(!panicking && (delivered&127)==32){
                        live[0]=0xec000243;
                        unsigned info=__atomic_load_n(&canoeIO.depthInfo,__ATOMIC_ACQUIRE);
                        unsigned depth=info>>16,code=depth>16?17:depth;
                        live[3]=(info&65535)|((code&15)<<16)|((code&16)<<21)|
                            __atomic_load_n(&hesIts.report,__ATOMIC_ACQUIRE);
                        for(unsigned q=0;q<2;q++){
                            live[4+q]=__atomic_load_n(&dispatchIO.served[q],__ATOMIC_RELAXED);
                            live[6+q]=__atomic_load_n(&canoeIO.queueIrqs[q],__ATOMIC_RELAXED);
                            live[8+q]=__atomic_load_n(&dispatchIO.cores[q],__ATOMIC_RELAXED) |
                                (__atomic_load_n(hesIts.events+q,__ATOMIC_RELAXED)<<8);
                            // A failed redistributor enable cannot have ESI
                            // events. Reuse only the 21 event bits in lane 0.
                            // The report acquire above publishes the trace.
                            if(!q && ((live[3]>>20)&7)==5 && !(live[3]&(1u<<24)) &&
                               !(live[8]>>8) && hesIts.its.ctlTrace)
                                live[8]|=hesIts.its.ctlTrace<<8;
                            // Code 17 was impossible in the original EC packet.
                            // Preserve 21 bits per ESI counter at larger depths.
                            if(depth>16)live[8+q]=(live[8+q]&0x1fffffff)|
                                ((((depth-1)>>(3*q))&7u)<<29);
                        }
                    }else if(!panicking && (delivered&127)==96){
                        live[0]=0xeb000243;
                        live[3]=hesWideLimit()|__atomic_load_n(&dispatchIO.stats,__ATOMIC_RELAXED);
                        live[4]=__atomic_load_n(&dispatchIO.issued,__ATOMIC_RELAXED);
                        live[5]=__atomic_load_n(&dispatchIO.paired,__ATOMIC_RELAXED);
                        live[6]=__atomic_load_n(&dispatchIO.exhausted,__ATOMIC_RELAXED);
                        live[7]=__atomic_load_n(&hes_ws_submit_ok,__ATOMIC_RELAXED);
                        live[8]=__atomic_load_n(&hes_ws_submit_fail,__ATOMIC_RELAXED);
                        live[9]=__atomic_load_n(&hes_gui_events,__ATOMIC_RELAXED);
#endif
                    }else if(!panicking && (delivered&127)==64){
                        uint64_t hz;
                        __asm__ volatile("mrs %0, cntfrq_el0":"=r"(hz));
                        const uint64_t origin=__atomic_load_n(&hes_first_event[0],__ATOMIC_RELAXED);
                        live[0]=0xea000243;
                        live[3]=unsigned(hz);
                        for(unsigned i=1;i<5;i++){
                            const uint64_t value=__atomic_load_n(&hes_first_event[i],__ATOMIC_RELAXED);
                            live[3+i]=hz && origin && value>=origin ? unsigned((value-origin)*1000/hz):~0u;
                        }
                        live[8]=hz?unsigned(__atomic_load_n(&hesLockTicks,__ATOMIC_RELAXED)*1000/hz):~0u;
                        live[9]=hz?unsigned(__atomic_load_n(&hesCopyTicks,__ATOMIC_RELAXED)*1000/hz):~0u;
#endif
                    }else if(!panicking && (delivered&127)==120){
                        live[0]=0xe8000243;
                        for(unsigned j=0;j<7;j++)
                            live[3+j]=__atomic_load_n(canoeIO.report+j,__ATOMIC_RELAXED);
#endif
                    }else if(!panicking && (delivered&127)==56){
                        // Replace one ordinary DA sample. E2-E5 and panic keep their slots.
                        uint64_t route=__atomic_load_n(&hesRouteTicks,__ATOMIC_RELAXED);
                        uint64_t busy=__atomic_load_n(&hesBusyTicks,__ATOMIC_RELAXED);
                        live[0]=0xe7000243;
                        live[3]=unsigned(route>>32);live[4]=unsigned(route);
                        live[5]=unsigned(busy>>32);live[6]=unsigned(busy);
                        live[7]=__atomic_load_n(&hesTableReads,__ATOMIC_RELAXED);
                        live[8]=__atomic_load_n(&hesReadOps,__ATOMIC_RELAXED);
                        live[9]=__atomic_load_n(&storageReads,__ATOMIC_RELAXED);
                    }else if(!panicking && (delivered&31)==8){
                        // Preserve priority events and E2. One timing sample per 32 replies.
                        uint64_t hz;
                        __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(hz));
                        uint64_t busy=__atomic_load_n(&hesBusyTicks,__ATOMIC_RELAXED);
                        live[0]=0xe3000243;
                        live[3]=unsigned(hz);
                        live[4]=unsigned(busy>>32);live[5]=unsigned(busy);
                        live[6]=__atomic_load_n(&hesWorstTicks,__ATOMIC_RELAXED);
                        live[7]=hesLinkGears;live[8]=hesLinkMode;
                        live[9]=__atomic_load_n(&hesReadOps,__ATOMIC_RELAXED);
                    }else if(!panicking && (delivered&31)==2){
                        live[0]=0xe2000243;
                        live[3]=__atomic_load_n(&hesReadOps,__ATOMIC_RELAXED);
                        live[4]=__atomic_load_n(&storageReads,__ATOMIC_RELAXED);
                        live[5]=__atomic_load_n(&hesDemandPages,__ATOMIC_RELAXED);
                        live[6]=__atomic_load_n(&hesCachePages,__ATOMIC_RELAXED);
                        live[7]=__atomic_load_n(&hesAheadPages,__ATOMIC_RELAXED);
                        live[8]=__atomic_load_n(&hesShortPolls,__ATOMIC_RELAXED);
                        live[9]=__atomic_load_n(&hesSleepPolls,__ATOMIC_RELAXED);
#endif
                    }else if((delivered&31)==1){
                        live[0]=0xde000243;
                        live[3]=native_owner_data_stage;live[4]=native_owner_data_status;
                        live[5]=native_gpu_addon_files;live[6]=native_gpu_addon_failed;
                        live[7]=native_owner_boot_shim_stage;live[8]=native_owner_boot_shim_status;
                        live[9]=__atomic_load_n(&hes_drops,__ATOMIC_RELAXED);
                    }else if(delivered&7){
                        if(!logId)logId=hes_take(logLine);
                        if(logId){
                            live[0]=0xdd000243;live[3]=(logId<<2)|logPart;
                            for(unsigned j=0;j<6;j++){
                                unsigned word=0;
                                for(unsigned k=0;k<4;k++)word=(word<<8)|(unsigned char)logLine[24*logPart+4*j+k];
                                live[4+j]=word;
                            }
                            if(++logPart==4){logId=0;logPart=0;}
                        }
                    }
#endif
                    report=Report154(live,243);
                }
                if(!connected || !queue.event(*this,w,ctrl,done,true)){
#ifdef HES_JOINT_USB
                    if(queue.error==Command163::descriptor)return 0x60+queue.descriptorFault();
#endif
                    return 0x30+queue.error;
                }
#if defined(HES_JOINT_USB) && defined(HES_SYSTEM_ROOT)
                if(queue.superseded() && !pendingReported){
                    pendingReported=true;
                    hes_record("MARK USB SETUP_PENDING");
                }
#endif
                if(done){
                    ++delivered;
#ifdef HES_JOINT_USB
                    // Count only completed status stages, never prepared fragments.
                    if(panicStart!=~0u && delivered-panicStart==17)
                        __atomic_store_n(&hes_panic_sent,1u,__ATOMIC_RELEASE);
#endif
                }
#ifdef HES_JOINT_USB
                deadline.observe(elapsed,ctrl.address,ctrl.config);
#else
                if(ctrl.config && limit==40000)limit=tick+80000;
#endif
                if(ctrl.pending==Control160::setAddress && !((w>>1)&31) && ((w>>6)&15)==1){
                    if(!current())return 18;
                    d[448]=(d[448]&~0x3f8u)|(ctrl.value<<3);sync();
                }
                stage=ctrl.config?(delivered?0x51:0x50):ctrl.address?0x41:0x40;
            }
            if(!port.consume(n))return 19;
        }
        return stage;
    }
};
}

#include "../ufs/occupancy179.h"
namespace hesusb {
// Single-owner board policy for the D243 RAM boot before nub publication.
// No registration for general XNU boots. The early platform thread owns
// the complete session and never exports any of its six pages.
template<class K> struct EarlyUsb243 {
    inline static hesufs::Registry registry{};
    inline static unsigned state=0,firstRead=0,lastRead=0,fsr=0,command=0,firstOut=0,lastEvent=0,reportCount=0,bootState=0;
    inline static uint8_t *buffers[2]{};
    inline static hesufs::Occupancy179 occupancy{};
    static uintptr_t token(){return uintptr_t(&buffers);}
    static bool held(uintptr_t provider,uintptr_t domain,uint64_t epoch,unsigned slot,
                     unsigned sid,unsigned cb,unsigned asid){
        return __atomic_load_n(&state,__ATOMIC_ACQUIRE)==1 && provider==uintptr_t(&registry) &&
            domain==token() && epoch==1 && slot==3 && sid==64 && cb==3 && asid==3 &&
            !registry.usbQuarantined && ((registry.usbBank==3 && !registry.freePages[3]) ||
            (registry.usbBank==~0u && registry.freePages[3]));
    }
    static bool available(uintptr_t id,uint64_t pa){
        if(!held(registry.instance,id,1,3,64,3,3) || !buffers[0] || !buffers[1])return false;
        unsigned matches=0;
        for(unsigned i=0;i<6;i++){
            auto p=buffers[i>=4]+4096*(i%4);
            if(K::translate(p)==pa && K::translate(p+4095)==pa+4095)++matches;
        }
        return matches==1;
    }
    struct Pages {
        static uint8_t *alloc(size_t n){
            if((n!=8192 && n!=16384) || !held(registry.instance,token(),1,3,64,3,3))return nullptr;
            auto &buf=buffers[n==8192];
            if(buf)return nullptr;
            buf=K::alloc(n);return buf;
        }
        static void release(uint8_t *p,size_t n){
            auto &buf=buffers[n==8192];
            if(buf==p){buf=nullptr;K::release(p,n);}
        }
        static uint64_t translate(uint8_t *p){return K::translate(p);}
    };
    template<class Check,class Prepare,class Barrier>
    static __attribute__((noinline)) unsigned run(volatile uint32_t *g,volatile uint32_t *a,
        volatile uint32_t *c,volatile uint32_t *d,hesufs::Usb152::Handoff h,
        Check exclusive,Prepare prepare,Barrier sync,bool (*delay)(unsigned)){
        if(!g || !a || !c || !d || !exclusive() || !(g[8]&(1u<<14)))return 0xe6010000;
        unsigned old=0;
        if(!__atomic_compare_exchange_n(&state,&old,1u,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))
            return 0xe6020000;
        for(unsigned n=0;n<3;n++){
            sync();
            if(!occupancy.sample([&](unsigned off){return g[off/4];}) ||
               occupancy.counts!=0x202 || occupancy.banks[0]!=5 ||
               occupancy.banks[1] || occupancy.banks[2])return 0xe6030000|occupancy.failure;
        }
        auto &r=registry;
        r.gr0=g;r.gr1=a;r.instance=uintptr_t(&r);
        r.usb={r.instance,0,0,64,1,1,1,true,false,false,false,false,false};
        r.ufs.sid=0x60;
        r.mask=0xffffffff;r.pageAvailable=available;
        unsigned prep=prepare();
        if(prep)return prep;
        if(!exclusive() || (d[449]&0xc0000000) || !(d[451]&(1u<<22)) ||
           d[450] || d[456] || d[256] || d[257] || d[258] || d[259])return 0xe6040000;
        r.exclusive=true;r.coherent=true;r.quiescent=true;r.freePages[3]=c;
        SetupSession243<Pages> session(r,token(),1,held,h,d,delay);
        XdciSetup243::Descriptor desc{XdciSetup243::io.setup,8,0xc23};
        XdciSetup243::Addresses addresses{};
        unsigned result=0xe6050000;
        if(session.open(desc,addresses)){
            r.quiescent=false;
            uint32_t words[10]={0x243,0xe6};
            Report154 report(words,243);
            unsigned value=session.control([&](auto &port,auto *ring,auto &page,auto check){
                ControlPort243<decltype(check)> bus{d,port,page,check,report,c,bootState};
                for(unsigned retries=0;;++retries){
#ifdef HES_JOINT_USB
                    Command163 queue{true};
                    const unsigned before=bus.delivered;
#else
                    (void)retries;
                    Command163 queue{};
#endif
                    unsigned stage=bus.run(ring,queue);
                    reportCount=bus.delivered;command=queue.lastCommand;firstOut=queue.firstOut;lastEvent=bus.lastEvent;
#ifdef HES_JOINT_USB
                    if(stage!=10 && (stage!=14 || bus.delivered==before))return stage;
                    unsigned stop=restartStream243(stage,lastEvent,bus.delivered,retries,port,check,
                        [&](){IOSleep(100);return exclusive() && check() && port.halted() && prepare(true)==0;},ring,page);
                    if(stop)return stop;
                    // Keep the staged report and its sequence until status OUT.
                    // A fresh queue starts with a new SETUP on the reset ring.
#ifdef HES_SYSTEM_ROOT
                    if(stage==10)hes_record("MARK USB REARM SILENT");
                    else hes_record((lastEvent&0x100)?"MARK USB REARM RESET":"MARK USB REARM DISCONNECT");
#endif
#else
                    return stage;
#endif
                }
            });
            result=0xe6060000|(value<<8)|((d[451]>>18)&0x1f);
            r.quiescent=portStopped(d);
        }else result|=session.progress()<<8;
        firstRead=session.controlRead(false);lastRead=session.controlRead(true);
        sync();fsr=c[22];sync();
        if(!session.close() || r.usbQuarantined || buffers[0] || buffers[1]){
            r.usbQuarantined=true;
            __atomic_store_n(&state,3u,__ATOMIC_RELEASE);
            return result|0x80;
        }
        r.freePages[3]=nullptr;r.exclusive=false;
        __atomic_store_n(&state,2u,__ATOMIC_RELEASE);
        return result;
    }
    static bool portStopped(volatile uint32_t *d){return !(d[449]&0xc0000000) && (d[451]&(1u<<22));}
};
}
