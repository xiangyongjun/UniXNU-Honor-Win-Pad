#include "bank114.inc"
#include "hold117.h"
extern "C" boolean_t PE_parse_boot_argn(const char *,void *,int);
static void hesHold117(volatile uint32_t *screen) {
    uint32_t slot=0,base=0;
    bool found=PE_parse_boot_argn("heshold117",&slot,sizeof(slot));
    unsigned state=hesDecode117(found,slot,base);
    uint32_t size=state==8?0x10000:0;
    char label[]="D117 S0";
    label[6]+=state;
    cardText(screen,panelW,85,1800,label,18,state==8?0xff50efbc:0xffffbd4a);
    hesRow(screen,1910,'A',base,size);
    __asm__ volatile("dsb sy" ::: "memory");
    IOLog("HES D117 S%u BASE %08x SIZE %08x\n",state,base,size);
    hesUfs114(screen);
}
