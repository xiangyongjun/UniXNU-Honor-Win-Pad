extern "C++" {
#include "ufs107.h"
}
extern "C" vm_offset_t ml_io_map(vm_offset_t,vm_size_t);
static void hesUfs107(volatile uint32_t *screen) {
    HesUfsSample empty={};
    hesPanel(screen,340,1,0,empty);
    __asm__ volatile("dsb sy" ::: "memory");
    vm_offset_t va=ml_io_map(0x01d84000UL,0x1000UL);
    if(!va)return;
    for(unsigned pass=1;pass<=2;pass++){
        HesUfsSample s={};
        unsigned state=hesSample(s,[va](unsigned off)->uint32_t{
            uint32_t v=*reinterpret_cast<volatile uint32_t *>(va+off);
            __asm__ volatile("dsb sy" ::: "memory");
            return v;
        });
        hesPanel(screen,pass==1?340:1060,pass,state,s);
        __asm__ volatile("dsb sy" ::: "memory");
        IOLog("HES D107 UFS P%u S%u VER %x CAP %x HCE %x HCS %x MCQ %x RUN %x DB %x/%x BA %x:%x\n",
              pass,state,s.ver,s.cap,s.hce,s.hcs,s.mcq,s.run,s.db0,s.db1,s.hi,s.lo);
        if(state<6 || pass==2)break;
        IOSleep(10000);
    }
}
