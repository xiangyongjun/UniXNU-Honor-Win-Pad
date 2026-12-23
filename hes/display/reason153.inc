extern "C++" {
#include "row.h"
#include "usb151.h"
#include "../ufs/start152.h"
#include "reason146.h"
}
extern "C" vm_offset_t ml_io_map(vm_offset_t,vm_size_t);
extern volatile uint32_t hes_frame_count, hes_frame_state;
extern "C" boolean_t PE_parse_boot_argn(const char *,void *,int);
static void hesReason153(volatile uint32_t *screen){
    static unsigned once;
    if(__atomic_exchange_n(&once,1u,__ATOMIC_RELAXED))return;
    Reason146 r;
    auto sync=[](){__asm__ volatile("dsb sy" ::: "memory");};
    Usb151 u;
    static hesufs::Start152 startup;
    unsigned valid=0;
    hesufs::Plan153::Request request{~0u,~0u,~0u};
    volatile uint32_t *gr=nullptr,*attr=nullptr,*cb=nullptr,*dwc=nullptr;
    auto show=[&](unsigned err){
        for(unsigned i=panelW*340;i<panelW*1360;i++)screen[i]=0xff081433;
        cardText(screen,panelW,85,370,"D153",20,0xffffbd4a);
        hesRow(screen,540,'A',u.state,(u.bank.stage<<16)|u.event.step);
        hesRow(screen,680,'B',valid,u.bank.refs);
        hesRow(screen,820,'C',request.packed,request.progress);
        hesRow(screen,960,'D',u.bank.attr,u.bank.mode);
        hesRow(screen,1100,'E',u.bank.fsr,(err<<16)|r.remaining);
        sync();
    };
    if(hes_frame_state!=8||hes_frame_count!=24){show(20);return;}
    show(0);
    auto arg=[](const char *name)->unsigned{
        unsigned value=0;
        return PE_parse_boot_argn(name,&value,sizeof(value))?value:~0u;
    };
    u.probe<hesufs::XnuPages>([&](unsigned pa){
        auto p=reinterpret_cast<volatile uint32_t *>(ml_io_map(pa,4096));
        if(pa==0x15000000)gr=p;
        if(pa==0x15001000)attr=p;
        if(pa==0x15083000)cb=p;
        if(pa==0xa60c000)dwc=p;
        return p;
    },sync,[](unsigned ms){IOSleep(ms);},[&](){show(0);},arg);
    request={arg("plan153"),arg("usb135c"),arg("usb135d")};
    if(u.state==0x37){
        u.state=0x39;
        if(dwc && !u.words[2] && !u.words[3]){
            hesufs::Usb152::Handoff h{arg("rel139"),arg("usb135a"),arg("usb135b"),arg("cb136a"),arg("cb136b")};
            u.state=0x40;show(0);
            u.state=startup.observe(gr,attr,cb,h,sync,[&](){
                Event151 event;
                bool ok=event.trial<hesufs::XnuPages>();
                u.event.step=event.step;
                sync();
                return ok && dwc[449]==u.base.dctl && dwc[451]==u.base.status &&
                       !dwc[456] && !dwc[258] && !dwc[259];
            },valid,&request);
        }
    }
    IOLog("HES D153 USB stage %x bank %x trial %x plan %x progress %x\n",u.state,u.bank.stage,u.event.step,request.packed,request.progress);
    auto psci=[](unsigned fid,unsigned arg)->unsigned{
        register uint64_t x0 __asm__("x0")=fid,x1 __asm__("x1")=arg,x2 __asm__("x2")=0,x3 __asm__("x3")=0;
        __asm__ volatile("smc #0" : "+r"(x0),"+r"(x1),"+r"(x2),"+r"(x3) :: "memory","cc","x4","x5","x6","x7","x8","x9","x10","x11","x12","x13","x14","x15","x16","x17");
        return unsigned(x0);
    };
    unsigned err=r.run([](unsigned pa,unsigned size){
        return reinterpret_cast<volatile uint32_t *>(ml_io_map(pa,size));
    },sync,[](unsigned ms){IOSleep(ms);},psci,show);
    show(err);
    IOLog("HES D153 err %u status %x before %x after %x\n",err,r.status,r.before,r.after);
}
