extern "C++" {
#include "row.h"
#include "usb147.h"
#include "reason146.h"
}
extern "C" vm_offset_t ml_io_map(vm_offset_t,vm_size_t);
extern volatile uint32_t hes_frame_count, hes_frame_state;
static void hesReason147(volatile uint32_t *screen){
    static unsigned once;
    if(__atomic_exchange_n(&once,1u,__ATOMIC_RELAXED))return;
    Reason146 r;
    auto sync=[](){__asm__ volatile("dsb sy" ::: "memory");};
    Usb147 u;
    auto show=[&](unsigned err){
        for(unsigned i=panelW*340;i<panelW*1360;i++)screen[i]=0xff081433;
        cardText(screen,panelW,85,370,"D147",20,0xffffbd4a);
        hesRow(screen,540,'A',u.state,u.missing);
        hesRow(screen,680,'B',u.power,u.phy);
        hesRow(screen,820,'C',u.master,u.id);
        hesRow(screen,960,'D',u.hw,u.dsts);
        hesRow(screen,1100,'E',err,r.remaining);
        sync();
    };
    if(hes_frame_state!=8||hes_frame_count!=24){show(20);return;}
    show(0);
    u.probe([](unsigned pa){
        return reinterpret_cast<const volatile uint32_t *>(ml_io_map(pa,4096));
    },sync);
    IOLog("HES D147 USB stage %x missing %x id %x hw %x dsts %x\n",u.state,u.missing,u.id,u.hw,u.dsts);
    auto psci=[](unsigned fid,unsigned arg)->unsigned{
        register uint64_t x0 __asm__("x0")=fid,x1 __asm__("x1")=arg,x2 __asm__("x2")=0,x3 __asm__("x3")=0;
        __asm__ volatile("smc #0" : "+r"(x0),"+r"(x1),"+r"(x2),"+r"(x3) :: "memory","cc","x4","x5","x6","x7","x8","x9","x10","x11","x12","x13","x14","x15","x16","x17");
        return unsigned(x0);
    };
    unsigned err=r.run([](unsigned pa,unsigned size){
        return reinterpret_cast<volatile uint32_t *>(ml_io_map(pa,size));
    },sync,[](unsigned ms){IOSleep(ms);},psci,show);
    show(err);
    IOLog("HES D147 err %u status %x before %x after %x\n",err,r.status,r.before,r.after);
}
