extern "C++" {
#include "row.h"
#include "reason142.h"
}
extern "C" vm_offset_t ml_io_map(vm_offset_t,vm_size_t);
static void hesReason142(volatile uint32_t *screen){
    for(unsigned i=panelW*340;i<panelW*1600;i++)screen[i]=0xff081433;
    cardText(screen,panelW,85,370,"D142",20,0xffffbd4a);
    Reason142 r;
    auto barrier=[](){__asm__ volatile("dsb sy" ::: "memory");};
    barrier();
    unsigned err=r.read([](unsigned pa,unsigned span){
        return reinterpret_cast<volatile uint32_t *>(ml_io_map(pa,span));
    },barrier);
    IOLog("HES D142 err %u id %x owner %x status %x raw %x\n",err,r.id,r.owner,r.status,r.raw);
    hesRow(screen,540,'A',err,r.status);
    hesRow(screen,680,'B',r.version,r.count);
    hesRow(screen,820,'C',r.id,r.owner);
    hesRow(screen,960,'D',r.raw,err?~0u:r.raw>>1);
    barrier();
}
