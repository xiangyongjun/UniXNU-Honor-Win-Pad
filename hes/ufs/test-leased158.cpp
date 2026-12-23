#include "leased158.h"
#include <cassert>
using namespace hesufs;
struct Pages {
    alignas(4096) static inline uint8_t pool[20480];
    static inline unsigned live;
    static uint8_t *alloc(size_t n){live+=n/4096; return pool+(n==4096?16384:0);}
    static void release(uint8_t*,size_t n){live-=n/4096;}
    static uint64_t translate(uint8_t *p){return 0x8abc00000ULL+uintptr_t(p)-uintptr_t(pool);}
};
int main(){
 for(unsigned m=0;m<6;m++){
    Pages::live=0;
    alignas(4096) unsigned g[1024]{},a[1024]{},c[1024]{};
    g[0]=0x002d0406;g[8]=0x4c017e74;g[9]=0x60000051;g[10]=0x5211;
    g[512]=0x80000060;g[515]=0x40;g[771]=0x20003;a[3]=0x100ff;a[515]=1;
    c[0]=0xe0;c[4]=0x60;c[22]=0x400;
    Registry r{};r.gr0=g;r.gr1=a;r.freePages[3]=c;r.instance=1;
    r.coherent=r.quiescent=true;r.exclusive=m!=1;r.mask=0xffffffff;
    r.usb={1,0,0,64,1,1,1,true,false,false,false,false,false};
    if(m==5)r.cb3Reservation=1;
    Leased158<Pages> test;
    auto status=test.run(r,{0x13908,0x80303,0x4ffff,0x80010,0x8ff10},
        [&](Registry &,unsigned bank,unsigned sid,unsigned asid){
            assert(bank==3 && sid==64 && asid==3);
            if(c[8]){
                assert(c[8]==0xabc00000 && c[9]==0x30008);
                if(m==3)return false;
                if(m==4)g[515]|=0x80000000;
            }
            return m!=2;
        });
    bool held=m==3 || m==4;
    assert(status==(held?Usb152::quarantined:m?Usb152::denied:Usb152::complete));
    assert(Pages::live==(held?5u:0u) && r.usbQuarantined==held);
    assert((r.freePages[3]==nullptr)==held);
    assert(c[0]==0xe0 && (!c[8])==!held && (!c[9])==!held);
 }
}
