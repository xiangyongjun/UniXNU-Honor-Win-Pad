extern "C++" {
#include "bank114.h"
}
extern "C" vm_offset_t ml_io_map(vm_offset_t,vm_size_t);
static void hesUfs114(volatile uint32_t *screen) {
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
    vm_offset_t attr=0,mode=0;
    for(unsigned pass=1;pass<=2;pass++){
        unsigned state=hesRoute(s,[va](unsigned off)->uint32_t{
            uint32_t v=*reinterpret_cast<volatile uint32_t *>(va+off);
            __asm__ volatile("dsb sy" ::: "memory");
            return v;
        });
        if(state!=8){hesRoutePanel(screen,pass,state,s);break;}
        auto mapBank=[&](uint64_t page)->bool{
            if(page!=gr0Base+gr1 && page!=gr0Base+cb0)return false;
            vm_offset_t &mapped=page==gr0Base+gr1?attr:mode;
            if(!mapped)mapped=ml_io_map(page,0x1000UL);
            return mapped!=0;
        };
        uint64_t result=bankMode(s,mapBank,[&](unsigned off)->uint32_t{
            vm_offset_t address=off==gr1?attr:off==cb0?mode:va+off;
            uint32_t value=*reinterpret_cast<volatile uint32_t *>(address);
            __asm__ volatile("dsb sy" ::: "memory");
            return value;
        });
        state=hesBankPanel(screen,pass,s,result);
        __asm__ volatile("dsb sy" ::: "memory");
        IOLog("HES D114 SID60 P%u S%u ID %x/%x CTRL %x FAULT %x N %u SLOT %x SMR %x S2CR %x\n",
            pass,state,s.id0,s.id1,s.control,s.fault,s.matches,s.slot,s.smr,s.s2cr);
        if(state<4 || pass==2)break;
        IOSleep(10000);
    }
}
