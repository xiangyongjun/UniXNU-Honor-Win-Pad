extern "C++" {
#include "row.h"
#include "reason145.h"
}
extern "C" vm_offset_t ml_io_map(vm_offset_t,vm_size_t);
static void hesReason145(volatile uint32_t *screen){
    static unsigned once;
    if(__atomic_exchange_n(&once,1u,__ATOMIC_RELAXED))return;
    Reason145 r(HES_RTC_TARGET);
    auto sync=[](){__asm__ volatile("dsb sy" ::: "memory");};
    auto show=[&](unsigned err){
        for(unsigned i=panelW*340;i<panelW*1200;i++)screen[i]=0xff081433;
        cardText(screen,panelW,85,370,"D145",20,0xffffbd4a);
        hesRow(screen,540,'A',err,r.status);
        hesRow(screen,680,'B',r.feature,r.rtcId);
        hesRow(screen,820,'C',r.before,r.after);
        hesRow(screen,960,'D',r.now,r.target);
        hesRow(screen,1080,'E',r.matches,r.rtcOwner);
        sync();
    };
    auto psci=[](unsigned fid,unsigned arg)->unsigned{
        register uint64_t x0 __asm__("x0")=fid,x1 __asm__("x1")=arg,x2 __asm__("x2")=0,x3 __asm__("x3")=0;
        __asm__ volatile("smc #0" : "+r"(x0),"+r"(x1),"+r"(x2),"+r"(x3) :: "memory","cc","x4","x5","x6","x7","x8","x9","x10","x11","x12","x13","x14","x15","x16","x17");
        return unsigned(x0);
    };
    unsigned err=r.run([](unsigned pa,unsigned size){
        return reinterpret_cast<volatile uint32_t *>(ml_io_map(pa,size));
    },sync,[](unsigned ms){IOSleep(ms);},psci,show);
    show(err);
    IOLog("HES D145 err %u status %x before %x after %x\n",err,r.status,r.before,r.after);
}
