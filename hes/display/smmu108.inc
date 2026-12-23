extern "C++" {
#include "ufs107.h"
#include "smmu108.h"
}
extern "C" vm_offset_t ml_io_map(vm_offset_t,vm_size_t);
static void hesUfs108(volatile uint32_t *screen) {
    HesUfsSample u={};
    hesPanel(screen,340,1,0,u);
    __asm__ volatile("dsb sy" ::: "memory");
    vm_offset_t hc=ml_io_map(0x01d84000UL,0x1000UL);
    if(!hc)return;
    unsigned ready=hesSample(u,[hc](unsigned off)->uint32_t{
        uint32_t v=*reinterpret_cast<volatile uint32_t *>(hc+off);
        __asm__ volatile("dsb sy" ::: "memory");
        return v;
    });
    hesPanel(screen,340,1,ready,u);
    HesRoute s={};
    hesRoutePanel(screen,2,0,s);
    __asm__ volatile("dsb sy" ::: "memory");
    if(ready!=9)return;
    IOSleep(2000);
    vm_offset_t va=ml_io_map(0x15000000UL,0x1000UL);
    if(!va)return;
    for(unsigned pass=1;pass<=2;pass++){
        unsigned state=hesRoute(s,[va](unsigned off)->uint32_t{
            uint32_t v=*reinterpret_cast<volatile uint32_t *>(va+off);
            __asm__ volatile("dsb sy" ::: "memory");
            return v;
        });
        hesRoutePanel(screen,pass,state,s);
        __asm__ volatile("dsb sy" ::: "memory");
        IOLog("HES D108 SID60 P%u S%u ID %x/%x CTRL %x FAULT %x N %u SLOT %x SMR %x S2CR %x\n",
            pass,state,s.id0,s.id1,s.control,s.fault,s.matches,s.slot,s.smr,s.s2cr);
        if(state<4 || pass==2)break;
        IOSleep(10000);
    }
}
