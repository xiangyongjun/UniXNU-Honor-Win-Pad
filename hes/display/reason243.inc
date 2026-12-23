extern "C++" {
#include "row.h"
#ifndef HES243_HOST
#include "checkpoint243.h"
static Checkpoint243 title243{};
#define HES_ROUTE_ONLY
#include "smmu108.h"
#undef HES_ROUTE_ONLY
static volatile uint32_t *epGr243;
extern "C" unsigned hes_ep_route243(unsigned hi,unsigned lo){
    auto base=__atomic_load_n(&title243.screen,__ATOMIC_ACQUIRE);
    auto gr=__atomic_load_n(&epGr243,__ATOMIC_ACQUIRE);
    if(!gr)return 0;
    HesRoute r{};
    unsigned state=hesRoute(r,[gr](unsigned off){
        unsigned value=gr[off/4];
        __asm__ volatile("dsb sy" ::: "memory");
        return value;
    },0x40);
    if(!base)return state;
    // Keep exact addresses private. Show stream state, match count and bank.
    unsigned left=(state<<28)|((r.matches&255)<<20)|(r.s2cr&0x3ffff);
    unsigned right=((hi?1u:0u)<<31)|((hi>15?1u:0u)<<30)|((lo&15)<<24)|
                   ((r.control&0x400)<<10)|(r.fault&0xffff);
    for(unsigned y=960;y<1040;y++)
        for(unsigned x=85;x<1301;x++)base[y*panelW+x]=0xff101d32;
    hesRow(base,960,'S',left,right);
    __asm__ volatile("dsb sy" ::: "memory");
    return state;
}
// DF: single-use rows between the old progress bars, independent of the QR worker.
extern "C" __attribute__((noinline)) void hes_cell243(unsigned row,unsigned cell){
    auto base=__atomic_load_n(&title243.screen,__ATOMIC_ACQUIRE);
    if(!base || row>=4)return;
    static_assert(1208+4*40+16<=panelW && 1550+24+12<1550+52);
    for(unsigned n=0;n<5;n++){
        unsigned color=(cell&(16u>>n))?0xffffbd4a:0xff68fff0;
        for(unsigned y=0;y<12;y++){
            auto dst=base+(1574+52*row+y)*panelW+1208+40*n;
            for(unsigned x=0;x<16;x++)dst[x]=color;
        }
    }
}
extern "C" __attribute__((noinline)) void hes_progress243(unsigned stage,bool busy){
    title243.progress(stage,busy);
}

extern "C" __attribute__((noinline)) void hes_irq_live243(unsigned code){
    title243.irq(code);
    __asm__ volatile("dsb sy" ::: "memory");
}
extern "C" void hes_dma_sink243(void (*)(unsigned,unsigned));
extern "C" __attribute__((noinline)) void hes_dma_live243(unsigned code,unsigned value){
    // D2 uses 4..7 for command MMIO. Ignore CE's TRB-only callbacks.
    if(code==16 || code==17)return;
    title243.dma(code,value);
    __asm__ volatile("dsb sy" ::: "memory");
}
extern "C" __attribute__((noinline)) void hes_live243(unsigned field,unsigned value){
    if(field>=13)title243.side(field,value);
    else title243.sample(field,value);
    __asm__ volatile("dsb sy" ::: "memory");
}
extern "C" __attribute__((noinline)) void hes_checkpoint243(unsigned code){
    title243.mark(code);
    __asm__ volatile("dsb sy" ::: "memory");
}
extern "C" unsigned hes_start_result217();
extern "C" unsigned hes_native225();
extern "C" unsigned hes_missing243(bool);
extern "C" unsigned hes_irq243();
extern "C" unsigned hes_base243();
extern "C" unsigned hes_pm_pair243();
extern "C" unsigned hes_first_power243();
extern "C" unsigned hes_event_bits243();
extern "C" unsigned hes_regs243();
extern "C" unsigned hes_reset_trace243();
extern "C" unsigned hes_reset_photo243();
extern "C" unsigned hes_config_sample243();
#include "../usb/stock243.h"
extern "C" unsigned hes_ss_arm243(const hesusb::Stock243*,unsigned);
extern "C" unsigned hes_transport237();
extern "C" unsigned hes_removal243();
extern "C" unsigned hes_first_removal243();
extern "C" unsigned hes_detail243();
extern "C" unsigned hes_clients233();
extern "C" unsigned hes_history232();
#endif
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
extern "C" vm_offset_t ml_io_map(vm_offset_t,vm_size_t);
extern volatile uint32_t hes_frame_count, hes_frame_state;
extern "C" boolean_t PE_parse_boot_argn(const char *,void *,int);
extern "C" int OSKextLoadKextWithIdentifier(const char *);
extern "C" uint32_t OSKextGetLoadTagForIdentifier(const char *);
extern "C" unsigned hes_publish_dwc3(unsigned *,volatile uint32_t *(*)());
static unsigned hesPsci243(unsigned fid,unsigned arg){
        register uint64_t x0 __asm__("x0")=fid,x1 __asm__("x1")=arg,x2 __asm__("x2")=0,x3 __asm__("x3")=0;
        __asm__ volatile("smc #0" : "+r"(x0),"+r"(x1),"+r"(x2),"+r"(x3) :: "memory","cc","x4","x5","x6","x7","x8","x9","x10","x11","x12","x13","x14","x15","x16","x17");
        return unsigned(x0);
}
#ifndef HES243_HOST
#include "return243.h"
#include "liveqr243.h"
extern "C" unsigned hes_poll243();
static Return243 return243;
static void hesFallback243(void *,wait_result_t){
    hes_live243(15,1);
    IOSleep(100);
    hes_live243(16,1);
    IOSleep(900);
    hes_live243(17,1);
    LiveQr243 live;
    for(unsigned tick=0;tick<400;tick++){
        live.refresh(title243,hes_poll243());
        IOSleep(10);
    }
    hes_live243(18,1);
    live.refresh(title243,hes_poll243());
    if(return243.claim(Return243::fallback)){
        hes_live243(19,1);
        Reason146 request;
        auto show=[&](unsigned err){
            if(!err && request.remaining==15)hes_checkpoint243(17);
            if(!err && request.remaining==1)hes_checkpoint243(18);
            if(err==16)hes_checkpoint243(19);
            auto base=__atomic_load_n(&title243.screen,__ATOMIC_ACQUIRE);
            if(!base)return;
            live.refresh(title243,hes_poll243());
            // Unused space to the right of the QR, away from live samples.
            unsigned v=err?err:request.remaining;
            char label[]={err?'E':'F',char('0'+v/10),char('0'+v%10),0};
            for(unsigned y=1450;y<1510;y++)
                for(unsigned x=1200;x<1344;x++)base[y*panelW+x]=0xff081433;
            cardText(base,panelW,1200,1450,label,12,0xffffbd4a);
            __asm__ volatile("dsb sy" ::: "memory");
        };
        unsigned err=request.run([](unsigned pa,unsigned size){
            return reinterpret_cast<volatile uint32_t *>(ml_io_map(pa,size));
        },[](){__asm__ volatile("dsb sy" ::: "memory");},[](unsigned ms){IOSleep(ms);},
        hesPsci243,show);
        show(err);
        hes_checkpoint243(20);
        return243.finish();
    }
    thread_terminate(current_thread());
}
#endif
static void hesReason243(volatile uint32_t *screen){
// Local page membership only. Never publish as a platform grant.
struct HesPinned243 {
    uint64_t addr[6]{};
    bool live=false;
    bool open(const uint64_t (&pages)[6]){
        if(live)return false;
        for(unsigned i=0;i<6;i++){
            uint64_t p=pages[i];
            if(p<0x80000000ULL || p>>36 || (p&4095))return false;
            for(unsigned j=0;j<i;j++)if(p==pages[j])return false;
        }
        for(unsigned i=0;i<6;i++)addr[i]=pages[i];
        live=true;return true;
    }
    bool contains(uint64_t pa)const{
        if(live)for(auto p:addr)if(pa==p)return true;
        return false;
    }
    void close(){live=false;for(auto &p:addr)p=0;}
};
    static unsigned once;
    if(__atomic_exchange_n(&once,1u,__ATOMIC_RELAXED))return;
    // Query before taking the HES locks. A match never authorizes DMA.
    unsigned nubStage243=0;
    unsigned detail243=0;

    unsigned loads243=0;
#ifndef HES243_HOST
    // Snapshot all three before loading any dependencies. No manual start or MMIO here.
    const char *bundles[]={"com.apple.iokit.IOUSBDeviceFamily","com.apple.driver.AppleUSBXDCI",
                           "com.apple.iokit.IOUSBHostFamily"};
    loads243=0xa00;
    for(unsigned i=0;i<3;i++)
        if(OSKextGetLoadTagForIdentifier(bundles[i])!=~0u)loads243|=1u<<i;
    for(unsigned i=0;i<3;i++){
        if(OSKextGetLoadTagForIdentifier(bundles[i])!=~0u)continue;
        int rc=OSKextLoadKextWithIdentifier(bundles[i]);
        if(rc)loads243|=8u<<i;
        IOLog("HES D243 load %s rc %x\n",bundles[i],unsigned(rc));
    }
    for(unsigned i=0;i<3;i++)
        if(OSKextGetLoadTagForIdentifier(bundles[i])!=~0u)loads243|=64u<<i;
#endif
    unsigned driver243=0;
    unsigned services243=0;
    Reason146 r;
#ifdef HES243_HOST
    r.remaining=8;
#else
    r.remaining=15;
    unsigned stageHs243=0,handoffPhoto243=0,probeState243=0,pipeStatus243=0;
    bool preview243=false,countdown243=false,titleArmed243=false;
    volatile const uint32_t *phyDomain243=nullptr;
#endif
    auto sync=[](){__asm__ volatile("dsb sy" ::: "memory");};
    Usb151 u;
    static hesufs::Start152 startup;
    unsigned layout243=0,adjacent243=0,resources243=0,valid=0,missing243=0xff,clock243=0,trial243=0;
    hesufs::Plan153::Request request{~0u,~0u,~0u};
    volatile uint32_t *gr=nullptr,*attr=nullptr,*cb=nullptr,*dwc=nullptr;
    uint32_t config[6]={};
    volatile uint32_t *clockPage=nullptr;
    unsigned trace[4]={}, bankIssue=0;
    unsigned sample=0, mismatch=0;
    hesusb::Audit157 audit;
    hesusb::Preflight172 usb;
    hesusb::Reset178 reset, address;
    static hesufs::Occupancy179 routes;
    unsigned retained=~0u, modes=~0u;
    bool blocked=true;
    unsigned raw243=~0u;
    unsigned fw=~0u;
    bool finished=false,logged=false;
    auto show=[&](unsigned err){
        // Reserve the live part of the title once the live cells are armed.
        unsigned clearFrom=340;
#ifndef HES243_HOST
        if(titleArmed243)clearFrom=540;
#endif
        for(unsigned i=panelW*clearFrom;i<panelW*1360;i++)screen[i]=0xff081433;
        cardText(screen,panelW,85,343,"D243 E6",10,0xffffbd4a);
#ifndef HES243_HOST
        if(!titleArmed243)Checkpoint243::labels(screen);

#endif
        uint32_t words[10]={u.state,(u.bank.stage<<16)|u.event.step,audit.pass,audit.checked,
            audit.high,audit.bad,raw243,fw,(usb.flags<<20)|((reset.stage?8+reset.stage:sample)<<16)|u.bank.fsr,(err<<16)|r.remaining};
        if(u.state==0xEA || u.state==0xED){
            words[2]=routes.banks[0];words[3]=routes.banks[1];
            words[4]=routes.banks[2]|(routes.samples<<17)|(routes.failure<<24);
            words[5]=routes.counts;
            // EA already requires banks 0 and 2 only. Preserve ED's full bitmap.
            if(u.state==0xEA){words[3]=0xd1000000u|(clock243<<9)|missing243;words[4]|=trial243;
                if(words[2]==5 && resources243 && !bankIssue && words[5]==0x202){
                    words[2]=(resources243<<16)|0xc000|adjacent243;
                    words[5]|=((layout243&0x8000)|services243)<<16;
                }}
            if(bankIssue)words[5]=bankIssue;
        }
        if(u.state==0xEB){words[2]=retained;words[3]=modes;}
        if(u.state==0xF4){
            words[2]=(address.probe<<24)|address.mask;
            words[3]=address.firstBad;
            words[4]=address.probe>=3?address.sizeRead:address.observed;
            words[5]=address.probe>=3?address.sizeRestore:address.restored;
        }
        if(u.state==0xF3 && reset.stage==2){
            for(unsigned i=0;i<4;i++)words[2+i]=trace[i];
        }else if(u.state==0xF3 && reset.mask){
            words[2]=(reset.phase<<24)|reset.mask;
            words[3]=reset.firstBad;
            words[4]=reset.ctlRaw;
            words[5]=reset.statusRaw;
        }
        // Keep all four F3 trace words. Pack known stage and step in two bytes.
        if(u.state==0xF3 && words[1]==0x00080007 && (services243&0x4000))
            words[1]=(services243<<16)|0x0807;
        if(finished && (words[6]==0x38071 || words[6]==0x38011))
        {
#ifndef HES243_HOST
            if(u.state==0x38){words[2]=hes_native225();words[3]=0x24300000u|(hes_irq243()<<4)|nubStage243;words[4]=hes_clients233();words[5]=hes_history232();if(words[3]&256)words[4]=(words[4]&0xfffc0000u)|hes_base243();if(words[3]&256)words[5]=(words[5]&0xff000000u)|hes_detail243();
                // Low four bits retain seconds. Upper half retains reset errors.
                if(!err){
                    unsigned events=hes_event_bits243();
                    // 8 none, 9 chain teardown, A individual removal, C both. B is legacy.
                    unsigned route=(events>>5)&3u;
                    unsigned tag=route==3?12u:8u+route;
                    if(route==2 && (words[3]&256)){
                        tag=14;
                        words[5]=hes_regs243();
                    }
                    words[9]|=((tag<<12)|(hes_first_power243()&127u)|((events&31u)<<7))<<16;
                }
                unsigned pm=hes_transport237();
                unsigned level=(pm&2052)==2052?((pm>>8)&7):0;
                words[9]|=0x8000u|(level<<12)|(hes_pm_pair243()<<4);
                // Preserve the configuration nibble. E is the original untagged record.
                if((words[3]&8192) && (words[4]>>28)==14){
                    unsigned phase=hes_removal243();
                    unsigned first=hes_first_removal243();
                    unsigned tag=(phase==2 && first && first<=9)?first:9u+phase;
                    if(phase)words[4]=(words[4]&0x0fffffffu)|(tag<<28);
                }
            }
#endif
            if(nubStage243==15 && (detail243&255)<16)
                words[6]=(words[6]==0x38071?0x8000u:0u)|((detail243>>8)&0x7fff);
            words[6]|=((0xd0u|nubStage243)<<24)|((detail243&63)<<18);
        }
        if(finished && words[7]==0xc8280)words[7]|=loads243<<20;
#ifndef HES243_HOST
        if(finished && u.state==0x38 && stageHs243){
            if(handoffPhoto243)words[8]=handoffPhoto243;
            if(stageHs243==9 && (handoffPhoto243>>24)==0xe6){
                using Early=hesusb::EarlyUsb243<hesufs::XnuPages>;
                words[2]=Early::reportCount;words[3]=Early::lastEvent;
                words[4]=Early::firstRead;words[5]=Early::lastRead;
                words[6]=Early::fsr;words[7]=Early::command;
            }
            if(stageHs243==3){
                words[8]=hes_reset_photo243();
                if(preview243 && (words[8]>>24)==0xbf && !(words[8]&4095))words[8]|=10;
            }
            // A right: A5, device handoff stage, native reset flags, bank/event nibbles.
            words[1]=0xa5000000u|(stageHs243<<16)|((hes_reset_trace243()&255u)<<8)|
                     ((u.bank.stage&15u)<<4)|(u.event.step&15u);
            if(stageHs243==3 && !preview243 && nubStage243==15 && (words[2]&7)==7 &&
               !(words[1]&0xff00) && (words[8]>>24)==0xbf && !(words[8]&4095))
                words[8]|=hes_config_sample243();
        }
#endif
#ifndef HES243_HOST
        if(countdown243 && !err && r.remaining==15)hes_checkpoint243(17);
        if(countdown243 && !err && r.remaining==1)hes_checkpoint243(18);
        if(countdown243 && err==16)hes_checkpoint243(19);
#endif
        // Preserve nonzero reset errors and the countdown.
        if(!err && finished && (u.state==0xEA || u.state==0xF3))words[9]|=driver243<<16;
        for(unsigned i=0;i<5;i++)hesRow(screen,540+140*i,char('A'+i),words[2*i],words[2*i+1]);
        if(finished || err){
            Report154 report(words,243);
            static_assert(panelW==1440 && panelH>=1760);
            Qr154(report).drawPair(screen,false);
            if(!logged || err){
                // End-to-end software check only. No endpoint or address programming.
                hesusb::Control160 host{};
                constexpr uint8_t requests[][8]={{0,5,12},{0,9,1},{0xc0,0x5a,0x45,0x48,0,0,96}};
                bool ok=true;
                for(unsigned i=0;i<2;i++){
                    auto step=host.setup(requests[i],8,0x1234,1,&report);
                    ok=ok && step.action==hesusb::Control160::status;
                    host.complete(ok);
                }
                auto response=host.setup(requests[2],8,0x1234,1,&report);
                ok=ok && response.action==hesusb::Control160::data && response.size==96;
                for(unsigned i=0;ok && i<96;i++)ok=response.bytes[i]==uint8_t(report.text[i]);
                if(ok)IOLog("%.96s\n",reinterpret_cast<const char *>(response.bytes));
                else {IOLog("D243 EP0 replay failed\n");IOLog("%s\n",report.text);}
                logged=true;
            }
        }
        sync();
    };
    if(hes_frame_state!=8||hes_frame_count!=24){show(20);return;}
    show(0);
    auto arg=[](const char *name)->unsigned{
        unsigned value=0;
        return PE_parse_boot_argn(name,&value,sizeof(value))?value:~0u;
    };
    retained=arg("ret183");modes=arg("mod183");
    // Exact D183 pair: both stable M=0, nonzero SCTLR, empty tables.
    // Only admit the existing halted probe, never infer DMA ownership.
    const bool inactivePair=retained==0x52001001u && modes==0x54849849u;
    const bool enabledPair=retained==0x52000000u && (modes&0xfff83f83u)==0x54003003u;
    blocked=!(inactivePair || enabledPair);
    fw=arg("cb159");raw243=arg("t169");
    u.probe<hesufs::XnuPages>([&](unsigned pa){
        auto p=reinterpret_cast<volatile uint32_t *>(ml_io_map(pa,4096));
        if(pa==0x139000)clockPage=p;
#ifndef HES243_HOST
        if(pa==0x150000)phyDomain243=p;
#endif
        if(pa==0x15000000)gr=p;
        if(pa==0x15001000)attr=p;
        if(pa==0x15083000)cb=p;
        if(pa==0xa60c000)dwc=p;
        return p;
    },sync,[](unsigned ms){IOSleep(ms);},[&](){show(0);},arg);
    // Usb151 has now checked the clock state and controller signature.
#ifndef HES243_HOST
    volatile uint32_t *mux243=nullptr;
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
        if(!mux243)mux243=reinterpret_cast<volatile uint32_t *>(ml_io_map(0xa6f8000,4096));
        if(!mux243)return 0;
        sync();
        unsigned q=mux243[0x808/4],ss=dwc[176],hs=dwc[128];
        sync();
        if(q==~0u || ss==~0u || hs==~0u || q!=mux243[0x808/4] ||
           ss!=dwc[176] || hs!=dwc[128])return 0;
        if(q&0x109u)return 50;
        return (ss&0x80020000u) || (hs&0x80000040u)?49:(stopped?48:51);
    };
    const unsigned beforePipe243=u.state==0x37?pipeSample243():0;
    probeState243=u.state;
    pipeStatus243=beforePipe243;
    const bool runningPipe243=beforePipe243==51;
    auto delay243=[](unsigned us){IODelay(us);};
    hesusb::Hs243<decltype(sync),decltype(delay243)> hs243{dwc,mux243,clockPage,sync,delay243};
    stageHs243=(beforePipe243==48 || runningPipe243)?
        hs243.preflight(gr,cb,[](unsigned ms){IOSleep(ms);},runningPipe243):1;
    if(stageHs243==7)handoffPhoto243=hs243.rejectionPhoto;
    // Gate native publication before XDCI can program the event ring.
    // Stage 9 records the pre-publish route, not a transfer fault.
    if(!stageHs243){
        __atomic_store_n(&epGr243,gr,__ATOMIC_RELEASE);
        unsigned route=hes_ep_route243(0,0);
        if(route!=8 && route!=9){
            stageHs243=9;
            handoffPhoto243=0xe6000000u|route;
            if(route==4 && !blocked){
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
                auto prepare=[&]()->unsigned{
                    auto map=[](unsigned pa,unsigned size){
                        return reinterpret_cast<volatile uint32_t*>(ml_io_map(pa,size));
                    };
                    Reason146 observer{};
                    unsigned rep=hesusb::Photo243::repeater(observer,map,sync);
                    using Stock=hesusb::Stock243;
                    Stock board{dwc,mux243,map(Stock::linkPage,4096),map(Stock::refPage,4096),
                        map(Stock::hsPage,4096),map(Stock::eudPage,4096),
                        {clockPage,phyDomain243,mux243,map(hesusb::Ss243::page,4096),
                         map(hesusb::Ss243::commonPage,4096)},runningPipe243,sync,delay243};
                    if(!board.start(rep))return board.fault;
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
                        ((hes_frame_state&255)<<24)|((hes_frame_count&255)<<16)|((stage&255)<<8)|(loads243&255);
                    handoffPhoto243=hesusb::EarlyUsb243<hesufs::XnuPages>::run(gr,attr,cb,dwc,
                        handoff,exclusive,prepare,sync,[](unsigned us){IODelay(us);return true;});
                });
                if(gate!=hesufs::Apps193::checked || stage!=0x57)
                    handoffPhoto243=0xe6090000u|(stage<<8)|gate;
            }
        }
    }
    if(!stageHs243){
        auto mapPhoto=[](unsigned pa,unsigned size){
            return reinterpret_cast<volatile uint32_t*>(ml_io_map(pa,size));
        };
        Reason146 observer{};
        unsigned rep=hesusb::Photo243::repeater(observer,mapPhoto,sync);
        using Stock=hesusb::Stock243;
        Stock board{dwc,mux243,mapPhoto(Stock::linkPage,4096),mapPhoto(Stock::refPage,4096),
                    mapPhoto(Stock::hsPage,4096),mapPhoto(Stock::eudPage,4096),
                    {clockPage,phyDomain243,mux243,mapPhoto(hesusb::Ss243::page,4096),
                     mapPhoto(hesusb::Ss243::commonPage,4096)},runningPipe243,sync,delay243};
        handoffPhoto243=hes_ss_arm243(&board,rep);
        stageHs243=handoffPhoto243?2:3;
    }
    if(u.state==0x37 && dwc && stageHs243==3){
        static volatile uint32_t *shared243=nullptr;
        shared243=dwc;
        sync();
#ifndef HES243_HOST
        // Leave a visible checkpoint if native startup does not return.
        preview243=true;
        u.state=0x38;finished=true;show(0);finished=false;logged=false;u.state=0x37;
        preview243=false;
        title243.open(screen);
        hes_dma_sink243(hes_dma_live243);
        titleArmed243=true;
        hes_checkpoint243(1);
        thread_t helper=nullptr;
        if(kernel_thread_start(hesFallback243,nullptr,&helper)==KERN_SUCCESS)
            thread_deallocate(helper);
        else hes_live243(15,2);
#endif
        nubStage243=hes_publish_dwc3(&detail243,[](){return shared243;});
#ifndef HES243_HOST
        hes_checkpoint243(15);
        if(!return243.claim(Return243::normal)){
            while(!return243.done())IOSleep(50);
            hes_dma_sink243(nullptr);
            title243.close();
            return;
        }
        if(nubStage243==15 && detail243==24){
            detail243=hes_start_result217();

        }
#endif
        sync();
    }
#endif
#ifndef HES243_HOST
    const char *classes[]={"IOMapper","QcomDwc3Nub","QcomDwc3Xdci","QcomDwc3Xhci",
                           "AppleUSBXDCI","IOUSBHostDevice","IOResources"};
    // Discard partial snapshots on invalidation. Never wait for a driver.
    // Only test metaclass presence. Do not instantiate or retain driver objects.
    driver243=0xc000;
    for(unsigned i=0;i<7;i++){
        const OSSymbol *name=OSSymbol::withCString(classes[i]);
        if(!name){driver243&=~0x4000u;continue;}
        if(OSMetaClass::getMetaClassWithName(name))driver243|=1u<<i;
        name->release();
    }
    services243=0x4000;
    for(unsigned attempt=0;attempt<3;attempt++){
        IORegistryIterator *it=IORegistryIterator::iterateOver(gIOServicePlane,kIORegistryIterateRecursively);
        if(!it)break;
        unsigned count=0,found=0,matched=0;
        while(auto entry=it->getNextObject()){
            if(++count>4096)break;
            auto service=OSDynamicCast(IOService,entry);
            if(!service)continue;
            const auto state=service->getState();
            for(unsigned i=0;i<7;i++)if(service->metaCast(classes[i])){
                found|=1u<<i;
                if((state&kIOServiceMatchedState) && !(state&kIOServiceInactiveState))
                    matched|=1u<<i;
            }
        }
        bool complete=count<=4096 && it->isValid();
        it->release();
        if(complete){
            driver243|=matched<<7;
            services243|=0x2000|((count>63?63:count)<<7)|found;
            break;
        }
        if(count>4096)break;
    }
#endif
#ifndef HES243_HOST
    // Dedicated native boot: never reset or program the controller after handing it off.
    if(u.state==0x37){u.state=0x38;hes_checkpoint243(16);}
#endif
    request={arg("plan153"),arg("usb135c"),arg("usb135d")};
    request.localAsid=3;
    const char *keys[]={"pre156a","pre156b","pre156c","pre156d","pre156e","pre156f"};
    constexpr unsigned expected[]={0x1f000,1,0xe0,0x60,0,0};
    for(unsigned i=0;i<6;i++)if(arg(keys[i])!=expected[i])mismatch|=1u<<i;
    if(u.state==0x37 && mismatch)u.state=0x81;
    if(u.state==0x37){
        u.state=0x39;
        if(dwc && !u.words[2] && !u.words[3]){
            hesufs::Usb152::Handoff h{arg("rel139"),arg("usb135a"),arg("usb135b"),arg("cb136a"),arg("cb136b")};
            u.state=0x40;show(0);
            auto gate=hesufs::Apps193::observe([&](){
                if(hesufs::Apps193::observe([](){})!=hesufs::Apps193::contention){
                    u.state=0x58;
                    return;
                }
                hesusb::Trial192<hesufs::XnuPages> event;
                u.state=startup.observe(gr,attr,cb,h,sync,[&](){
                    // Capture CB3 configuration around the pinned event page trial.
                    auto snapshot=[&](bool first){
                        sync();
                        if(cb[0]!=0xe0 || attr[3]!=0x100ff || gr[515]!=0x40 ||
                           gr[771]!=0x20003 || dwc[72]!=0x33313130)return false;
                        usb.sample([&](unsigned off){return dwc[off/4];},first);
                        const uint32_t values[]={attr[0x80c/4],cb[0x10/4],cb[0x38/4],
                                                 cb[0x3c/4],dwc[0x144/4],dwc[0x14c/4]};
                        sync();
                        for(unsigned i=0;i<6;i++){
                            if(first)config[i]=values[i];
                            if(values[i]==~0u || values[i]!=config[i])return false;
                        }
                        return true;
                    };
                    sample=1;
                    if(!snapshot(true))return false;
                    constexpr unsigned after[]={1,0x60,0,0,0x01092486,0x90420086};
                    for(unsigned i=0;i<6;i++)if(config[i]!=after[i])mismatch|=1u<<(8+i);
                    if(mismatch)return false;
                    sample=2;

                    bool ok=event.runPinned([&](){
                        sync();
                        sample=3;
                        if(!snapshot(false))return false;
                        sample=4;
                        return dwc[72]==0x33313130 && dwc[68]==u.base.gctl &&
                               dwc[449]==u.base.dctl && dwc[451]==u.base.status &&
                               !dwc[456] && dwc[256]==u.words[0] && dwc[257]==u.words[1] &&
                               !dwc[258] && !dwc[259];
                    },audit,[&](uint32_t bus,auto postCheck,auto &page){
                        if(fw!=0xC8280 || (raw243!=0x38011 && raw243!=0x38071))return;
                        auto capture=[&](){
                            sync();
                            return routes.sample([&](unsigned off){return gr[off/4];});
                        };
                        if(blocked || !capture())return;
                        // D179 reference profile. Never infer platform ownership.
                        if(routes.banks[0]!=5 || routes.banks[1] || routes.banks[2] ||
                           routes.counts!=0x202){routes.failure|=64;return;}
                        auto wait=[](unsigned ms){IOSleep(ms);};
                        // Only the two previously sampled, retained banks. Never claim ownership.
                        auto bank0=reinterpret_cast<volatile uint32_t *>(ml_io_map(0x15080000,4096));
                        auto bank2=reinterpret_cast<volatile uint32_t *>(ml_io_map(0x15082000,4096));
                        uint32_t baseline[2][6]={};
                        auto banksOK=[&](unsigned phase){
                            for(unsigned b=0;b<2;b++){
                                auto p=b?bank2:bank0;
                                unsigned issue=0;
                                if(!p)issue=1;
                                else for(unsigned pass=0;pass<2;pass++){
                                    sync();
                                    uint64_t t0=*reinterpret_cast<volatile uint64_t *>(p+8);
                                    uint64_t t1=*reinterpret_cast<volatile uint64_t *>(p+10);
                                    uint32_t v[]={p[0],p[12],uint32_t(t0),uint32_t(t0>>32),
                                                  uint32_t(t1),uint32_t(t1>>32)};
                                    if(!v[0] || v[0]==~0u || v[1]==~0u || t0==~0ULL || t1==~0ULL)issue|=2;
                                    if(((v[3]>>16)&255)==3 || ((v[5]>>16)&255)==3)issue|=4;
                                    if(inactivePair ? ((v[0]&1) || v[1] || t0 || t1) : (!(v[0]&1) || !t0))issue|=8;
                                    for(unsigned i=0;i<6;i++){
                                        if(!phase && !pass)baseline[b][i]=v[i];
                                        else if(baseline[b][i]!=v[i])issue|=16;
                                    }
                                }
                                bankIssue|=issue<<(8*b);
                            }
                            if(bankIssue){bankIssue|=(phase+1)<<16;routes.failure|=128;}
                            return !bankIssue;
                        };
                        // CB3 must still be detached. Never disclose a table address.
                        auto detached=[&](unsigned phase){
                            if(!banksOK(phase))return false;
                            unsigned issue=0;
                            uint64_t first[6]={};
                            for(unsigned pass=0;pass<2;pass++){
                                sync();
                                uint64_t v[]={cb[0],*reinterpret_cast<volatile uint64_t *>(cb+8),
                                    *reinterpret_cast<volatile uint64_t *>(cb+10),cb[12],cb[0x7f4/4],cb[22]};
                                constexpr unsigned expected[]={0xe0,0,0,0,0,0x400};
                                for(unsigned i=0;i<6;i++){
                                    if(v[i]!=expected[i])issue|=1u<<i;
                                    if(v[i]==((i==1||i==2)?~0ULL:0xffffffffULL))issue|=128;
                                    if(pass && v[i]!=first[i])issue|=64;
                                    first[i]=v[i];
                                }
                            }
                            if(issue){bankIssue=(issue<<24)|((phase+1)<<16);routes.failure|=128;}
                            return !issue;
                        };
                        if(!clockPage || !detached(0))return;
                        // Compare the same GCC registers used by Usb151, without clock writes.
                        auto clockDiff=[&](){
                            unsigned flags=0;
                            const unsigned offsets[]={1,6,36,37,10,11};
                            for(unsigned i=0;i<6;i++){
                                unsigned v=clockPage[offsets[i]];
                                if(v==~0u)flags|=0x40;
                                if(i>=4 ? (v&0x80000001u)!=1u : v!=(i?0x08000001u:0xfa22f800u))
                                    flags|=1u<<i;
                            }
                            return flags;
                        };
                        sync();
                        unsigned before=clockDiff();
                        reset.run(usb,dwc,gr,cb,sync,wait);
                        if(reset.stage==2){
                            // Read-only after timeout. Never resume the probe on late completion.
                            sync();
                            trace[0]=0x85000000u | before | (clockDiff()<<8);
                            trace[1]=dwc[449];
                            trace[2]=dwc[451];
                            unsigned polls=0;
                            trace[3]=trace[1];
                            while(polls<8 && (trace[3]&0xc0000000u)==0x40000000u){
                                wait(100);sync();++polls;
                                trace[3]=dwc[449];
                            }
                            trace[0]|=(polls<<16);
                            if(clockDiff()!=before)trace[0]|=1u<<20;
                            if(dwc[451]!=trace[2])trace[0]|=1u<<21;
                            if(dwc[68]!=u.base.gctl)trace[0]|=1u<<22;
                            if(reset.ctlRaw)trace[0]|=1u<<23;
                        }
                        if(capture() && detached(1) && !usb.flags && (!reset.stage || reset.stage==6))
                            address.run(usb,dwc,gr,cb,sync,wait,bus);
                        if(capture() && detached(2) && address.probe==4){
                            // QSCRATCH_GENERAL_CFG at wrapper + 0xf8808, 181cf dwc3-qcom.c.
                            // Read only after the halted controller and detached bank checks.
                            auto wrapper=reinterpret_cast<volatile uint32_t *>(ml_io_map(0xa6f8000,4096));
                            if(wrapper && !usb.flags && !routes.failure){
                                auto q=wrapper[0x808/4],hs=dwc[128],ss=dwc[176];
                                sync();
                                auto hctl=wrapper[0x810/4],sctl=wrapper[0x830/4],cfg=dwc[448];
                                sync();
                                if(hctl==~0u || sctl==~0u || cfg==~0u || q==~0u || hs==~0u || ss==~0u)clock243=64;
                                else if(hctl!=wrapper[0x810/4] || sctl!=wrapper[0x830/4] || cfg!=dwc[448] || q!=wrapper[0x808/4] || hs!=dwc[128] || ss!=dwc[176])clock243=96;
                                else clock243=32|(q&1)|((q&8)>>2)|((q&256)>>6)|((hs&64)>>3)|((ss>>13)&16)|
                                    ((128|(cfg&7)|((hctl>>17)&8)|((hctl>>24)&16)|
                                      ((sctl>>19)&32)|((hs<<3)&64))<<7);
                            }
                            auto post=audit;
                            post.pass=1;
                            if(!postCheck(post)){routes.failure|=128;bankIssue=4u<<16;return;}
                            auto issue=hesusb::prepare189(page,[&](unsigned i){return dwc[i];},sync);
                            // D195 profile only. No Run/Stop or endpoint commands.
                            if(!issue && clock243==0x4aa0 && !before && !routes.failure){
                                const unsigned old=dwc[448], high=old&~7u;
                                auto idle=[&](){
                                    sync();
                                    hesusb::Preflight172 now{};
                                    now.sample([&](unsigned off){return dwc[off/4];},true);
                                    hesufs::Inventory inv{};
                                    auto r=inv.inspect([&](unsigned off){return gr[off/4];},true);
                                    return !now.flags && !r.errors && !r.usbMatches && r.ufsMatches==1 &&
                                        !r.ufsRoute && r.bankZero==1 && !clockDiff() && detached(2) &&
                                        dwc[72]==0x33313130 && dwc[68]==0x102004 &&
                                        !dwc[256] && !dwc[257] && !dwc[456] &&
                                        !(dwc[449]&0xc0000000u) && (dwc[451]&(1u<<22));
                                };
                                if((old&7)==5 && idle() && dwc[448]==old){
                                    dwc[448]=high;
                                    sync();
                                    auto seen=dwc[448];
                                    if(seen==old)trial243=2;
                                    else if(!idle() || dwc[448]!=seen || (seen&~7u)!=high)trial243=4;
                                    else{
                                        // Only the HS software session bit. Leave SS power and clocks alone.
                                        unsigned session=0;
                                        auto &ctrl=wrapper[0x810/4];
                                        const unsigned saved=ctrl, validBit=1u<<20;
                                        if(seen==high && (saved&0x10100000u)==0x10000000u &&
                                           !(wrapper[0x808/4]&0x109) && !(wrapper[0x830/4]&(1u<<24)) &&
                                           idle() && dwc[448]==high && ctrl==saved){
                                            ctrl=saved|validBit;
                                            sync();
                                            unsigned latched=ctrl;
                                            if(latched==saved)session=2;
                                            else if(latched!=(saved|validBit) || ctrl!=latched)session=4;
                                            else{
                                                ctrl=saved;
                                                sync();
                                                session=ctrl==saved?1:3;
                                            }
                                        }
                                        trial243=4;
                                        if(idle() && dwc[448]==seen){
                                            dwc[448]=old;
                                            sync();
                                            trial243=dwc[448]!=old?3:seen!=high || !idle()?4:1;
                                        }
                                        trial243|=session<<4;
                                        // DWC3 control endpoint parameters only. Never write DEPCMD.
                                        auto params=[&](unsigned dir,auto nested)->unsigned{
                                            unsigned base=512+4*dir;
                                            auto &p0=dwc[base+2];
                                            auto &p1=dwc[base+1];
                                            auto &cmd=dwc[base+3];
                                            const unsigned a=p0,b=p1,c=cmd;
                                            const unsigned size=64u<<3,events=(dir<<25)|0x500u;
                                            auto stopped=[&](){
                                                return idle() && dwc[448]==high && cmd==c && !(c&0x400);
                                            };
                                            if(a==~0u || b==~0u || c==~0u || !stopped() ||
                                               a!=p0 || b!=p1)return 4;
                                            p0=size;
                                            sync();
                                            bool first=p0==size;
                                            bool second=false;
                                            if(first && stopped()){
                                                p1=events;
                                                sync();
                                                second=p1==events && p0==size;
                                                if(!stopped())return 4;
                                                if(second){
                                                    nested();
                                                    if(!stopped())return 4;
                                                    second=p1==events && p0==size;
                                                }
                                                p1=b;
                                                sync();
                                            }
                                            if(!stopped())return 4;
                                            p0=a;
                                            sync();
                                            if(p0!=a || p1!=b)return 3;
                                            if(!stopped())return 4;
                                            return first && second?1:2;
                                        };
                                        if(trial243==0x11 && idle() && dwc[448]==old && ctrl==saved){
                                            dwc[448]=high;
                                            sync();
                                            if(idle() && dwc[448]==high && ctrl==saved){
                                            auto out=params(0,[&](){
                                                trial243|=params(1,[](){})<<12;
                                            });
                                            trial243|=out<<8;
                                            }
                                            if(idle() && dwc[448]==high){
                                                dwc[448]=old;
                                                sync();
                                                if(dwc[448]!=old)trial243=3;
                                                else if(!idle() || ctrl!=saved)trial243=4;
                                            }else trial243=4;

                                        }
                                    }
                                }
                            }
                            if(issue){routes.failure|=128;bankIssue=(5u<<16)|(issue<<24);}
                        }
                    });
                    u.event.step=event.step;
                    return ok;
                },valid,&request);
                if(u.state==0x57){
                    bool ready=event.finish(audit,[&](const uint64_t (&pages)[6]){
                        bool idle=false;
                        bool locked=startup.locked([&](hesufs::Registry &reg){
                            missing243=hesufs::Usb152::missing(reg,cb);
                            // CPU-private eligibility only. No mapping or ownership inferred.
                            unsigned flags=64;
                            // Five forward and reverse edges, then the number of 16 KiB blocks.
                            adjacent243=layout243=0;
                            uint64_t lowest=pages[0],highest=pages[0];
                            unsigned pair=0,blocks=0;
                            for(unsigned i=0;i<6;i++){
                                const auto p=pages[i];
                                if(p<lowest)lowest=p;
                                if(p>highest)highest=p;
                                bool first=true;
                                for(unsigned j=0;j<i;j++,pair++){
                                    if((p>>14)==(pages[j]>>14)){
                                        first=false;
                                        layout243|=1u<<pair;
                                    }
                                }
                                blocks+=first;
                                if(i && p>pages[i-1] && p-pages[i-1]==4096)adjacent243|=1u<<(i-1);
                                if(i && p<pages[i-1] && pages[i-1]-p==4096)adjacent243|=1u<<(i+4);
                            }
                            adjacent243|=blocks<<10;
                            for(unsigned i=0;i<6;i++){
                                const uint64_t pa=pages[i];
                                // Occupied 4 KiB offsets within 16 KiB blocks, independent of ownership.
                                flags|=1u<<(12+((pa>>12)&3));
                                if(pa>=0x80000000ULL && !(pa>>36) && !(pa&4095))flags|=1u<<i;
                                for(unsigned j=0;j<i;j++)if(pa==pages[j])flags&=~64u;
                            }
                            if((flags&127)==127 && highest-lowest==5*4096){
                                layout243|=0x8000;
                                // For a contiguous run, encode the permutation by Lehmer rank.
                                unsigned rank=0;
                                for(unsigned i=0;i<6;i++){
                                    unsigned smaller=0;
                                    for(unsigned j=i+1;j<6;j++)smaller+=pages[j]<pages[i];
                                    rank=rank*(6-i)+smaller;
                                }
                                adjacent243=(blocks<<10)|rank;
                            }
                            if(reg.instance && reg.usb.provider==reg.instance)flags|=128;
                            if(reg.instance && reg.ufs.provider==reg.instance)flags|=256;
                            if(reg.pageAvailable)flags|=512;
                            if(cb && reg.freePages[3]==cb)flags|=1024;
                            HesPinned243 pinned;
                            bool pass=pinned.open(pages);
                            for(auto p:pages)pass=pass && pinned.contains(p) && !pinned.contains(p+1);
                            uint64_t foreign=0x80000000ULL;
                            for(unsigned i=0;i<7 && pinned.contains(foreign);i++)foreign+=4096;
                            pass=pass && !pinned.contains(foreign) && !pinned.contains(1ULL<<36);
                            pinned.close();
                            for(auto p:pages)pass=pass && !pinned.contains(p);
                            if(pass)flags|=2048;
                            resources243=flags;
                            idle=!(missing243&128) && reg.gr0==gr && reg.gr1==attr;
                        });
                        // Physical identities are checked on both sides of this window.
                        return locked && idle && pages[4]!=pages[5];
                    });
                    u.event.step=event.step;
                    if(!ready)u.state=0x56;
                }
            });
            if(gate!=hesufs::Apps193::checked)u.state=0x58;
        }
    }
    if(u.state==0x57 && u.event.step==7)u.state=0x77;
    if(u.state==0x77 && audit.pass==3 && audit.checked==6144)u.state=0x97;
    if(u.state==0x97){
        bool known=(fw&0xfff)==0x280;
        u.state=!known?0xA1:fw==0xC8280 && (raw243==0x38011 || raw243==0x38071)?(blocked?0xEB:routes.failure?0xED:address.stage?(address.probe==4 && routes.samples==3 && request.progress==5?0xEA:0xF4):reset.cleared?0xFD:reset.stage==6?0xFC:reset.stage==5?0xF2:reset.stage?0xF3:usb.flags?0xF1:0xFB):0xC1;
    }
    finished=true;
    show(0);
    IOLog("HES D243 USB stage %x bank %x trial %x plan %x progress %x\n",u.state,u.bank.stage,u.event.step,request.packed,request.progress);
    auto psci=hesPsci243;
#ifndef HES243_HOST
    countdown243=true;
#endif
    unsigned err=r.run([](unsigned pa,unsigned size){
        return reinterpret_cast<volatile uint32_t *>(ml_io_map(pa,size));
    },sync,[](unsigned ms){IOSleep(ms);},psci,show);
#ifndef HES243_HOST
    hes_checkpoint243(20);
    hes_dma_sink243(nullptr);
    title243.close();
#endif
    show(err);
    IOLog("HES D243 err %u status %x before %x after %x\n",err,r.status,r.before,r.after);
}
