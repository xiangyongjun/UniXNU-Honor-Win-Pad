#include "start152.h"
#include <cassert>
using namespace hesufs;
int main(){
 for(unsigned i=0;i<16;++i){
    alignas(4096) uint32_t g[1024]{},a[1024]{},c[1024]{};
    g[0]=0x002d0406; g[8]=0x4c017e74; g[9]=0x60000051; g[10]=0x5211;
    g[512]=0x80000060;g[515]=0x40;g[771]=0x20003;a[3]=0x100ff;c[0]=0xe0;c[22]=0x400;
    Start152 s;
    Usb152::Handoff h{0x13908,0x80303,0x4ffff,0x80010,0x8ff10};
    unsigned n=0;
    Plan153::Request request{i==10?0u:i==11?0x341u:0x340u,
                             i==14?~0u:0x4ffffu,i==15?0x80303u:0x4ffffu};
    if(i==1)h.release=0;
    if(i==2)g[515]|=1u<<31;
    if(i==3)c[8]=1;
    auto run=[&](){return s.observe(g,a,c,h,[](){},[&](){
        if(i==4 || i==12)c[0]++;
        if(i==5)g[516]=0x80000044;
        if(i==6)g[771]=0;
        return i!=7 && i!=13;
    },n,i>=9?&request:nullptr);};
    if(i==8){assert(s.locked([&](Registry&){assert(run()==0x40);}));continue;}
    unsigned expected[]={0x47,0x41,0x42,0x43,0x45,0x45,0x45,0x46,0,0x57,0x50,0x50,0x45,0x56,0x49,0x49};
    assert(run()==expected[i]);
    assert(s.locked([&](Registry &r){
        assert(!r.freePages[3]&&!r.exclusive&&!r.usb.attached&&!r.usbRoot);
        assert(r.usbQuarantined==((i>=4&&i<=6)||i==12));
        assert(bool(r.cb3Reservation)==(i==12));
        if(i>=14)assert(request.progress==0);
        else if(i>=9)assert(request.progress==((i==10||i==11)?1u:i==12?3u:5u));
        if(!i)assert(r.gr0==g&&r.gr1==a&&r.usb.sid==64&&r.ufs.sid==96&&n==1);
    }));
    if(!i)assert(run()==0x41);
 }
}
