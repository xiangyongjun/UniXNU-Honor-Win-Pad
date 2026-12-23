#include "native129.h"
static void show129(volatile uint32_t *s,const Report129 &r){
    unsigned y=1060;
    for(unsigned i=y;i<y+700;i++)for(unsigned x=0;x<panelW;x++)s[i*panelW+x]=0xff101d32;
    cardText(s,panelW,85,y+20,"D129 UFS",20,r.query==8&&r.restore==8?0xff50efbc:0xffffbd4a);
    hesRow(s,y+144,'A',r.nop,r.query);
    hesRow(s,y+250,'B',r.restore,r.door);
    hesRow(s,y+356,'C',r.ocs,r.header);
    hesRow(s,y+462,'D',r.is,r.fsr);
    hesRow(s,y+568,'E',r.device,0);
    __asm__ volatile("dsb sy" ::: "memory");
}
struct Live129 {
    vm_offset_t hc,mode,va,buf;
    volatile uint32_t *screen;
    uint32_t load(vm_offset_t a){
        uint32_t v=*reinterpret_cast<volatile uint32_t *>(a);
        __asm__ volatile("dsb sy" ::: "memory");return v;
    }
    uint32_t read(unsigned off){return load(hc+off);}
    uint32_t fault(){return load(mode+0x58);}
    bool route(){return load(mode)==0x0a9f00e0 && load(va)==0x002d0406 &&
        !load(va+0x48)&&load(va+0x800)==0x80000060&&!load(va+0xc00);}
    void wait(){IOSleep(1);}
    void progress(const Report129 &r){show129(screen,r);}
    void write(unsigned off,uint32_t val){
        *reinterpret_cast<volatile uint32_t *>(hc+off)=val;
        __asm__ volatile("dsb sy" ::: "memory");
    }
    void sync(){
        for(unsigned i=0;i<5120;i+=64){
            vm_offset_t a=buf+i;
            __asm__ volatile("dc civac, %0" :: "r"(a) : "memory");
        }
        __asm__ volatile("dsb sy" ::: "memory");
    }
};
static void live129(Live129 io,uint32_t base,uint32_t old,uint32_t task){
    Report129 r={};r.nop=1;
    show129(io.screen,r);
    IODeviceMemory *mem=IODeviceMemory::withRange(base,65536);
    if(!mem)return;
    IOMemoryMap *m=mem->map(kIOMapAnywhere|kIOMapCopybackCache);
    uint32_t tag=0,bad=0;
    if(m && m->getLength()==65536 && m->getPhysicalAddress()==base &&
       m->getVirtualAddress() && !(m->getVirtualAddress()&4095) &&
       PE_parse_boot_argn("hestag118",&tag,sizeof(tag)) && tag && tag<=0x7fffffff){
        io.buf=m->getVirtualAddress();
        auto w=reinterpret_cast<volatile uint32_t *>(io.buf);
        io.sync();
        if(hesCheck118(w,base,tag,bad)==8)run129(io,w,base,old,task,r);
    }
    show129(io.screen,r);
    if(m)m->release();
    mem->release();
}
