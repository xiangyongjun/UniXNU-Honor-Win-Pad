#include "usb152.h"
#include <cassert>
#include <initializer_list>
using namespace hesufs;
int main() {
    for (unsigned i=0;i<14;i++) {
        alignas(4096) uint32_t gr[1024]{}, attr[1024]{}, cb[1024]{};
        gr[0]=0x002d0406; gr[8]=0x4c017e74; gr[9]=0x60000051; gr[10]=0x5211;
        gr[512]=0x80000060; gr[515]=0x40; gr[771]=0x20003;
        attr[3]=0x100ff; cb[0]=0xe0; cb[22]=0x400;
        Registry r{};
        r.instance=1; r.exclusive=r.coherent=r.quiescent=true; r.mask=0xffffffff;
        r.usb={1,0,0,64,1,1,1,true,false,false,false,false,false};
        r.gr0=gr; r.gr1=attr; r.freePages[3]=cb;
        Usb152::Handoff h{0x13908,0x80303,0x4ffff,0x80010,0x8ff10};
        assert(Usb152::missing(r,cb)==32);
        for(auto mask:{0xa0000fffULL,0xa0001000ULL,0xa0001ffeULL}){
            r.mask=mask;
            assert(Usb152::missing(r,cb)==48);
            assert(Usb152::reserve(r,h,[]{assert(false);return false;})==Usb152::denied);
        }
        r.mask=0xa0001fffULL;
        if(i==1)r.freePages[3]=nullptr;
        if(i==2)r.exclusive=false;
        if(i==3)r.usb.bound=true;
        if(i==4)r.freePages[4]=cb;
        if(i==5)h.release=0;
        if(i==6)gr[515]|=0x80000000;
        if(i==7)cb[0]++;
        if(i==8)gr[516]=0x80000041,gr[772]=3;
        if(!i){
            r.cb3Reservation=1;
            assert(Usb152::reserve(r,h,[]{assert(false);return false;})==Usb152::denied);
            assert(r.freePages[3]==cb && r.usbBank==~0u);
            r.cb3Reservation=0;
        }
        bool ran=false;
        auto result=Usb152::reserve(r,h,[&]{
            ran=true;
            assert(!r.freePages[3] && r.usbBank==3);
            assert(Usb152::reserve(r,h,[]{return true;})==Usb152::denied);
            if(i==10)cb[22]++;
            if(i==11)gr[516]=0x80000041;
            if(i==12)r.quiescent=false;
            if(i==13)gr[771]=0;
            return i!=9;
        });
        assert(r.usbQuarantined==(i>=10));
        assert(ran==(!i || i>=9));
        assert(result==(!i?Usb152::complete:i<=5?Usb152::denied:i<=8?Usb152::stale:
                       i==9?Usb152::trialFailed:Usb152::quarantined));
        assert(r.usbBank==(i>=10?3u:~0u));
        assert(r.freePages[3]==((i==1 || i>=10)?nullptr:cb));
    }
}
