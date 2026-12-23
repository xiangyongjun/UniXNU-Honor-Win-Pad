extern "C++" {
#include "row.h"
#include "usb150.h"
#include "reason146.h"
}
extern "C" vm_offset_t ml_io_map(vm_offset_t,vm_size_t);
extern volatile uint32_t hes_frame_count, hes_frame_state;
static void hesReason150(volatile uint32_t *screen){
    static unsigned once;
    if(__atomic_exchange_n(&once,1u,__ATOMIC_RELAXED))return;
    Reason146 r;
    auto sync=[](){__asm__ volatile("dsb sy" ::: "memory");};
    Usb150 u;
    auto show=[&](unsigned err){
        for(unsigned i=panelW*340;i<panelW*1360;i++)screen[i]=0xff081433;
        cardText(screen,panelW,85,370,"D150",20,0xffffbd4a);
        hesRow(screen,540,'A',u.state,u.flags);
        hesRow(screen,680,'B',u.gctl,u.dctl);
        hesRow(screen,820,'C',u.usb2,u.pipe);
        hesRow(screen,960,'D',u.status,u.ep);
        hesRow(screen,1100,'E',u.route,(err<<16)|r.remaining);
        sync();
    };
    if(hes_frame_state!=8||hes_frame_count!=24){show(20);return;}
    show(0);
    u.probe([](unsigned pa){
        return reinterpret_cast<volatile uint32_t *>(ml_io_map(pa,4096));
    },sync,[](unsigned ms){IOSleep(ms);},[&](){show(0);});
    IOLog("HES D150 USB stage %x flags %x route %x status %x ep %x\n",u.state,u.flags,u.route,u.status,u.ep);
    auto psci=[](unsigned fid,unsigned arg)->unsigned{
        register uint64_t x0 __asm__("x0")=fid,x1 __asm__("x1")=arg,x2 __asm__("x2")=0,x3 __asm__("x3")=0;
        __asm__ volatile("smc #0" : "+r"(x0),"+r"(x1),"+r"(x2),"+r"(x3) :: "memory","cc","x4","x5","x6","x7","x8","x9","x10","x11","x12","x13","x14","x15","x16","x17");
        return unsigned(x0);
    };
    unsigned err=r.run([](unsigned pa,unsigned size){
        return reinterpret_cast<volatile uint32_t *>(ml_io_map(pa,size));
    },sync,[](unsigned ms){IOSleep(ms);},psci,show);
    show(err);
    IOLog("HES D150 err %u status %x before %x after %x\n",err,r.status,r.before,r.after);
}
