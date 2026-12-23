#include "platform192.h"
#include <cassert>
using namespace hesufs;
static unsigned calls,limit;
static Registry *changing;
alignas(4096) static uint32_t replacement[1024];
static bool held(uintptr_t id,uintptr_t domain,uint64_t epoch,unsigned slot,unsigned sid,unsigned cb,unsigned asid){
    assert(id==7 && slot==3 && sid==64 && cb==3 && asid==3);
    if(changing && calls==6)changing->freePages[3]=replacement;
    return domain==8 && epoch==11 && ++calls<=limit;
}
static bool page(uintptr_t id,uint64_t pa){return id==8 && pa<0x80006000;}
int main(){
    alignas(4096) uint32_t g[1024]{},a[1024]{},c[1024]{};
    g[0]=0x002d0406;g[8]=0x4c017e74;g[9]=0x60000051;g[10]=0x5211;
    g[512]=0x80000060;g[515]=0x40;g[771]=0x20003;
    a[3]=0x100ff;c[0]=0xe0;c[22]=0x400;
    Usb152::Handoff h{0x13908,0x80303,0x4ffff,0x80010,0x8ff10};
    for(unsigned i=0;i<30;i++){
        Start152 s;
        Registry r{};
        r.instance=7;r.exclusive=r.coherent=r.quiescent=true;r.mask=0xffffffff;
        r.usb={7,0,0,64,1,1,1,true,false,false,false,false,false};
        r.gr0=g;r.gr1=a;r.freePages[3]=c;r.pageAvailable=page;
        uint64_t p[]={0x80000000,0x80001000,0x80002000,0x80003000,0x80004000,0x80005000};
        unsigned valid=0;
        if(i!=26)assert(s.observe(g,a,c,h,[](){},[](){return true;},valid)==0x47);
        if(i==24)s.locked([](Registry &l){l.asid3Reservation=1;});
        if(i==27)r.freePages[3]=a;
        changing=i==29?&r:nullptr;
        replacement[0]=0xe0;replacement[22]=0x400;
        calls=0;limit=i<16?i:16;
        if(i==16)p[5]=p[0];
        if(i==17)p[1]++;
        if(i==18)p[3]=0x80006000;
        if(i==19)r.exclusive=false;
        if(i==20)r.gr1=g;
        if(i==21)r.pageAvailable=nullptr;
        auto result=Platform192::inspect(s,r,h,i==28?7:8,i==22?10:11,i==23?nullptr:held,p);
        bool lost=i>=7 && i<15;
        assert(result==(lost?Usb152::quarantined:i==15 || i==25?Usb152::complete:Usb152::denied));
        assert(r.usbQuarantined==lost && r.freePages[3]==(i==27?a:i==29?replacement:c) && r.usbBank==~0u);
        s.locked([&](Registry &l){assert(l.usbQuarantined==lost);});
    }
}
