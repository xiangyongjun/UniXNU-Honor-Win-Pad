// HES drives only the built-in DSI panel. Supply ArmCpu's optional display
// state for the static kernel link until an external display provider exists.
extern "C" { __attribute__((weak)) volatile uint32_t native_external_display_active=0; }
#ifdef HES_SYSTEM_ROOT
extern "C" void hes_record(const char *);
#endif
#ifdef HES_DESKTOP
extern "C" volatile uint32_t armcpu_smp_running, native_data_persist_state;
extern "C" volatile uint64_t native_data_persist_writes, native_data_persist_syncs, native_data_persist_errors;
extern "C" volatile unsigned hes_gpu_clients,hes_gpu_busy_pct;
extern "C" volatile unsigned hes_ws_submit_ok,hes_ws_submit_fail;
#ifdef HES_STORE_PROBE
extern "C" unsigned hes_persona_snapshot[6],hes_dock_snapshot[7];
#endif
extern "C" unsigned hes_store_check;
#endif
extern "C++" {
struct JointTransition {
    JointTransition(){
        hesDiskEnter();
#ifdef HES_UFS_PIN_ROUTES
        canoeIO.routes.invalidate();
#endif
    }
    ~JointTransition(){IOLockUnlock(diskLock);}
};
static volatile uint32_t *jointMapped;
#ifdef HES_TOUCH_GPI
#include "../package/HesGpiDomain.h"
// One transition after the desktop starts. The USB worker owns its own
// snapshot, so it cannot adopt an unannounced SMR or race a partial edit.
static unsigned hesGpiRevision;
static hesufs::TouchRoutes hesGpiSlots;
extern "C" bool hes_touch_attach(hes::GpiDomain *domain,uint64_t root){
    if(!domain)return false;
    unsigned freed=0;
    // Sec112 only emits this value when it released all CBs except 0 and 2.
    if(!diskLock || !hesGrPage || !hesGrAttr ||
       !PE_parse_boot_argn("ret183",&freed,sizeof(freed)) || freed!=0x52001001u){
        domain->step=0x20;domain->detail=freed;return false;
    }
    auto cb=reinterpret_cast<volatile uint32_t *>(ml_io_map(0x15084000,4096));
    if(!cb){domain->step=0x21;return false;}
    JointTransition lock;
    if(__atomic_load_n(&hesGpiRevision,__ATOMIC_RELAXED) || !diskIO.held()){
        domain->step=0x22;return false;
    }
    auto &inv=jointCb?jointInventory:hesOccupancy.inv;
    auto &slots=domain->routes;
    auto choose=[&](){
        return inv.chooseTouch(slots,domain->wantGpi,[](unsigned offset){
            return diskIO.load(hesGrPage+offset);
        }) && hesOccupancy.inv.canPinGpi(slots);
    };
    if(!choose()){
        // QUP1's SE DMA has its own SID. A busy or unavailable GPI
        // stream does not authorize any modification of that stream.
        domain->wantGpi=false;
        if(!choose()){domain->step=0x23;domain->detail=slots.qup;return false;}
    }
    __atomic_store_n(&hesGpiRevision,1u,__ATOMIC_SEQ_CST);
    hes::GpiDomain::barrier();
    bool ok=domain->attach(reinterpret_cast<volatile uint32_t *>(hesGrPage),
                           reinterpret_cast<volatile uint32_t *>(hesGrAttr),cb,root,inv);
    if(ok){
        hesGpiSlots=slots;
        hesOccupancy.inv.pinGpi(slots);
        if(jointCb)jointInventory.pinGpi(slots);
    }
    hes::GpiDomain::barrier();
    __atomic_store_n(&hesGpiRevision,ok?2u:3u,__ATOMIC_RELEASE);
    return ok && domain->live() && diskIO.held();
}
template<class Read> static hesufs::Routes hesUsbGpiAudit(hesufs::Inventory &inv,Read read){
    for(;;){
        auto start=__atomic_load_n(&hesGpiRevision,__ATOMIC_ACQUIRE);
        // Only this transition can be in flight. USB attach/detach already
        // hold diskLock, so the wait is reachable only during an EP0 scan.
        if(start==1){IOLockLock(diskLock);IOLockUnlock(diskLock);continue;}
        if(start==2 && !inv.gpi && inv.canPinGpi(hesGpiSlots))inv.pinGpi(hesGpiSlots);
        auto result=inv.comparePinned(read);
        hes::GpiDomain::barrier();
        if(start==__atomic_load_n(&hesGpiRevision,__ATOMIC_ACQUIRE))return result;
    }
}
#endif
#include "../usb/stock243.h"
#include "../ufs/apps193.h"
#include "../usb/audit157.h"
#include "../usb/hs243.h"
#include "../usb/photo243.h"
#include "../usb/ss243.h"
#include "usb151.h"
#include "report154.h"
#include "../usb/trial192.h"
#include "../usb/cb3_243.h"
#include "../usb/reset178.h"
#include "../ufs/occupancy179.h"
#include "../ufs/start152.h"
#include "reason146.h"
}
extern "C" boolean_t PE_parse_boot_argn(const char *,void *,int);

static unsigned jointStart(){
    if(!diskLock || hes_frame_state!=8 || hes_frame_count!=hesBootFrames)return 1;
    {JointTransition lock;if(!diskIO.held())return 2;}
    unsigned stageHs243=0,handoffPhoto243=0;
    volatile const uint32_t *phyDomain243=nullptr;
    auto sync=[](){__asm__ volatile("dsb sy" ::: "memory");};
    Usb151 u;
    u.base.base.power.waitForClocks=true;
    u.base.base.power.jointStartup=true;
    static hesufs::Start152 startup;
    volatile uint32_t *gr=nullptr,*attr=nullptr,*cb=nullptr,*dwc=nullptr;
    volatile uint32_t *clockPage=nullptr;
    unsigned retained=~0u, modes=~0u;
    auto arg=[](const char *name)->unsigned{
        unsigned value=0;
        return PE_parse_boot_argn(name,&value,sizeof(value))?value:~0u;
    };
    retained=arg("ret183");modes=arg("mod183");
    // Exact D183 pair: both stable M=0, nonzero SCTLR, empty tables.
    // Only admit the existing halted probe, never infer DMA ownership.
    const bool inactivePair=retained==0x52001001u && modes==0x54849849u;

    if(!inactivePair)return 3;
    u.probe<hesufs::XnuPages>([&](unsigned pa){
        auto p=reinterpret_cast<volatile uint32_t *>(ml_io_map(pa,4096));
        if(pa==0x139000)clockPage=p;
        if(pa==0x150000)phyDomain243=p;
        if(pa==0x15000000)gr=p;
        if(pa==0x15001000)attr=p;
        if(pa==0x15083000)cb=p;
        if(pa==0xa60c000)dwc=p;
        return p;
    },sync,[](unsigned ms){IOSleep(ms);},[](){},arg);
    // Usb151 has now checked the clock state and controller signature.
    if(u.state==2)return 0xd9010002u|(u.base.base.power.mismatch<<8);
    if(u.state!=0x37)return 0xd9010000u|u.state;
    auto delay243=[](unsigned us){IODelay(us);};
    hesusb::Hs243<decltype(sync),decltype(delay243)> hs243{dwc,nullptr,clockPage,sync,delay243};
    auto &mux243=hs243.q;
    bool triedMux=false;
    // Sample GCC only while the known controller profile is present.
    auto pipeSample243=[&]()->unsigned{
        if(!clockPage || !dwc || dwc[72]!=0x33313130u)return 0;
        unsigned stopped=0;
        constexpr unsigned offsets[]={10,11,26,27,28};
        for(unsigned i=0;i<5;i++){
            unsigned v=clockPage[offsets[i]];
            if(v==~0u || !(v&1u))return 0;
            stopped|=(v>>31)<<i;
        }
        if(stopped!=16u && stopped!=0)return 0;
        if(!triedMux){triedMux=true;mux243=reinterpret_cast<volatile uint32_t *>(ml_io_map(0xa6f8000,4096));}
        if(!mux243)return 0;
        sync();
        unsigned q=mux243[0x808/4],ss=dwc[176],hs=dwc[128];
        sync();
        if(q==~0u || ss==~0u || hs==~0u || q!=mux243[0x808/4] ||
           ss!=dwc[176] || hs!=dwc[128])return 0;
        if(q&0x109u)return 50;
        return (ss&0x80020000u) || (hs&0x80000040u)?49:(stopped?48:51);
    };
    auto sleepMs=[](unsigned ms){IOSleep(ms);};
    const unsigned beforePipe243=hs243.stablePipe(pipeSample243,sleepMs);
    if(beforePipe243!=48 && beforePipe243!=51)return beforePipe243;
    const bool runningPipe243=beforePipe243==51;
#ifdef HES_HWSCHED_RENDER
    stageHs243=hs243.preflight(gr,cb,sleepMs,runningPipe243,true);
    if(!stageHs243 && hs243.stablePipe(pipeSample243,sleepMs)!=beforePipe243)return 0xd905000au;
#else
    stageHs243=hs243.preflight(gr,cb,sleepMs,runningPipe243);
#endif
    if(stageHs243==1)return 0xd9050000u|beforePipe243;

    // Preserve both preflight masks without another controller read.
    if(stageHs243==7 && hs243.rejectionPhoto)return hs243.rejectionPhoto;
    if(stageHs243)return 0xd9000000|stageHs243;
    jointMapped=cb;
    hesufs::Usb152::Handoff handoff{arg("rel139"),arg("usb135a"),arg("usb135b"),
                                   arg("cb136a"),arg("cb136b")};
    hesufs::Plan153::Request local{arg("plan153"),arg("usb135c"),arg("usb135d")};
    local.localAsid=3;
    // This dedicated boot owns the peripheral before publication.
    // Reject any competing mapper, native controller or host stack.
    auto exclusive=[&](){
        if(!inactivePair || u.state!=0x37 || !dwc || !gr || !attr || !cb)return false;
        IORegistryIterator *it=IORegistryIterator::iterateOver(gIOServicePlane,kIORegistryIterateRecursively);
        if(!it)return false;
        unsigned count=0;
        bool ok=true;
        const char *names[]={"IOMapper","QcomDwc3Nub","QcomDwc3Xdci","QcomDwc3Xhci",
                             "AppleUSBXDCI","IOUSBHostDevice"};
        while(auto entry=it->getNextObject()){
            if(++count>4096){ok=false;break;}
            auto service=OSDynamicCast(IOService,entry);
            if(service)for(auto name:names)if(service->metaCast(name))ok=false;
            if(!ok)break;
        }
        ok=ok && count && it->isValid();
        it->release();return ok;
    };
    using Stock=hesusb::Stock243;
    Stock board{};
    auto prepare=[&](bool reconnect=false)->unsigned{
        auto map=[](unsigned pa,unsigned size){
            return reinterpret_cast<volatile uint32_t*>(ml_io_map(pa,size));
        };
        if(!reconnect){
            Reason146 observer{};
            unsigned rep=hesusb::Photo243::repeater(observer,map,sync);
            board=Stock{dwc,mux243,map(Stock::linkPage,4096),map(Stock::refPage,4096),
                map(Stock::hsPage,4096),map(Stock::eudPage,4096),
                {clockPage,phyDomain243,mux243,map(hesusb::Ss243::page,4096),
                 map(hesusb::Ss243::commonPage,4096)},runningPipe243,sync,delay243};
            if(!board.start(rep))return board.fault;
        }else{
            // The old EP0 address can survive a disconnect. Touch only the
            // stopped device, never re-run the PHY, clock or mux handoff.
            if(!board.powered() || !board.refsOn() || !board.laneReady() ||
               (dwc[449]&0xc0000000u) || !(dwc[451]&(1u<<22)) ||
               dwc[450] || dwc[456] || dwc[256] || dwc[257] || dwc[258] || dwc[259] ||
               (dwc[515]&0x400) || (dwc[519]&0x400) || (dwc[448]&7))return 0xe6070000;
            dwc[448]=dwc[448]&~0x3f8u;sync();
        }
        if(!board.idle())return 0xe6070000;
        dwc[449]=dwc[449]|0x40000000u;sync();
        for(unsigned i=0;i<100;i++){
            IOSleep(1);sync();
            if(!(dwc[449]&0x40000000u))return board.finishReset()?0:board.fault;
        }
        return 0xe6080000;
    };
    unsigned routes=0,stage=0;
    auto gate=hesufs::Apps193::observe([&](){
        stage=startup.observe(gr,attr,cb,handoff,sync,[](){return true;},routes,&local);
        if(stage!=0x57 || local.progress!=5)return;
        hesusb::EarlyUsb243<hesufs::XnuPages>::bootState=
            ((hes_frame_state&255)<<24)|((hes_frame_count&255)<<16)|((stage&255)<<8)|0xd9;
        handoffPhoto243=hesusb::EarlyUsb243<hesufs::XnuPages>::run(gr,attr,cb,dwc,
            handoff,exclusive,prepare,sync,[](unsigned us){IODelay(us);return true;});
    });
    if(gate!=hesufs::Apps193::checked || stage!=0x57)
        handoffPhoto243=0xe6090000u|(stage<<8)|gate;

    return handoffPhoto243;
}
static unsigned hesUsbExit=~0u;
static void jointWorker(void *,wait_result_t){
    unsigned result=jointStart();
    __atomic_store_n(&hesUsbExit,result,__ATOMIC_RELEASE);
    IOLog("HES D9 USB %x\n",result);
    thread_terminate(current_thread());
}
