extern "C++" {
#include "row.h"
#include "reason141.h"
}
extern "C" vm_offset_t ml_io_map(vm_offset_t,vm_size_t);
static void hesReason141(volatile uint32_t *screen){
    for(unsigned i=panelW*340;i<panelW*1600;i++)screen[i]=0xff081433;
    cardText(screen,panelW,85,370,"D141",20,0xffffbd4a);
    Reason141 r;
    auto barrier=[](){__asm__ volatile("dsb sy" ::: "memory");};
    barrier();
    unsigned err=r.read([](unsigned pa){
        return reinterpret_cast<volatile uint32_t *>(ml_io_map(pa,4096));
    },barrier);
    IOLog("HES D141 err %u id %x owner %x status %x raw %x\n",err,r.id,r.owner,r.status,r.raw);
    hesRow(screen,540,'A',err,r.status);
    hesRow(screen,680,'B',r.version,r.count);
    hesRow(screen,820,'C',r.id,r.owner);
    hesRow(screen,960,'D',r.raw,err?~0u:r.raw>>1);
    barrier();
}
