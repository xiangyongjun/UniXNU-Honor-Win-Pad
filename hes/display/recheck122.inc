#include "check118.h"
extern "C" boolean_t PE_parse_boot_argn(const char *,void *,int);
static unsigned hesRecheck122(uint32_t &bad){
    bad=0xffffffffu;
    uint32_t slot=0,base=0,tag=0;
    bool found=PE_parse_boot_argn("heshold117",&slot,sizeof(slot));
    unsigned state=hesDecode117(found,slot,base);
    if(state!=8)return state;
    if(!PE_parse_boot_argn("hestag118",&tag,sizeof(tag)) || !tag || tag>0x7fffffff)return 2;
    IODeviceMemory *mem=IODeviceMemory::withRange(base,65536);
    if(!mem)return 3;
    IOMemoryMap *m=mem->map(kIOMapAnywhere|kIOMapReadOnly|kIOMapCopybackCache);
    state=3;
    if(m && m->getVirtualAddress() && m->getLength()==65536 && m->getPhysicalAddress()==base)
        state=hesCheck118(reinterpret_cast<const volatile uint32_t *>(m->getVirtualAddress()),base,tag,bad);
    if(m)m->release();
    mem->release();
    return state;
}
