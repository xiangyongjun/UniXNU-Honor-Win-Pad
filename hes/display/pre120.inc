extern "C++" {
#include "pre120.h"
}
extern "C" vm_offset_t ml_io_map(vm_offset_t,vm_size_t);
static void hesUfs120(volatile uint32_t *screen) {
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
    cardText(screen,panelW,85,1080,"D120 P2 WAIT",16,0xffffbd4a);
    __asm__ volatile("dsb sy" ::: "memory");
    if(ready!=9)return;
    IOSleep(2000);
    vm_offset_t va=ml_io_map(0x15000000UL,0x1000UL);
    if(!va)return;
    vm_offset_t attr=0,mode=0;
    Hes120 previous={};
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
        if(state!=8)break;
        auto load=[](vm_offset_t a)->uint32_t{
            uint32_t v=*reinterpret_cast<volatile uint32_t *>(a);
            __asm__ volatile("dsb sy" ::: "memory");
            return v;
        };
        Hes120 v={};
        state=hesPre120(v,u,pass==1?nullptr:&previous,
            [&](unsigned off){return load(hc+off);},[&](){return load(mode+0x58);});
        previous=v;
        unsigned y=pass==1?340:1060;
        for(unsigned r=y;r<y+700;r++)
            for(unsigned x=0;x<panelW;x++)screen[r*panelW+x]=0xff101d32;
        char label[]="D120 P0 S0";
        label[6]+=pass;label[9]+=state;
        cardText(screen,panelW,85,y+20,label,20,state==8?0xff50efbc:0xffffbd4a);
        hesRow(screen,y+144,'A',v.is,v.fsr);
        hesRow(screen,y+250,'B',v.task,v.run);
        hesRow(screen,y+356,'C',v.hi,v.lo);
        hesRow(screen,y+462,'D',u.hi,u.lo);
        hesRow(screen,y+568,'E',v.endFsr,v.endRun);
        __asm__ volatile("dsb sy" ::: "memory");
        IOLog("HES D120 P%u S%u IS %x FSR %x TASK %x RUN %x\n",pass,state,v.is,v.fsr,v.task,v.run);
        // Repeat read-only sampling even on a fault or stopped task list.
        if((state!=8 && state!=2 && state!=5) || pass==2)break;
        IOSleep(10000);
    }
}
