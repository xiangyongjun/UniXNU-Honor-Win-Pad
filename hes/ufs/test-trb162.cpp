#include "../usb/trb162.h"
#include <cassert>
using namespace hesusb;
int main(){
    using T=Trb162;
    uint32_t words[10]={0xa9};
    Report154 report(words,159);
    for(unsigned mode=0;mode<11;++mode){
        T::Page p{};
        T t;
        Control160 c;
        bool done=false;
        auto finish=[&](unsigned dir){
            p.ctrl=p.ctrl&~1u;
            return t.complete(0x40|(dir<<1),c,done,0x1234,1,&report);
        };
        auto setup=[&](unsigned q,unsigned v,unsigned n){
            assert(!t.arm(p,1) && t.arm(p,0) && !t.arm(p,0));
            assert(p.ctrl==0x823 && p.lo==0xa0001040 && !p.hi && p.size==8);
            p.bytes[0]=q>>8;p.bytes[1]=q;p.bytes[2]=v;p.bytes[3]=v>>8;p.bytes[6]=n;
            p.size=0;
            assert(finish(0));
        };
        setup(5,12,0);
        assert(!c.address && t.arm(p,1) && p.ctrl==0x833 && !p.size);
        assert(finish(1) && c.address==12);
        setup(9,1,0);
        assert(t.arm(p,1) && finish(1) && c.config);
        setup(0xc05a,0x4845,96);
        assert(t.arm(p,1) && p.ctrl==0x853 && p.size==96);
        for(unsigned i=0;i<96;i++)assert(p.bytes[i]==uint8_t(report.text[i]));
        p.size=0;
        if(mode==1)p.size=1;
        if(mode==2)p.size=2u<<28;
        if(mode==3)p.lo=0;
        if(mode==4)p.hi=1;
        if(mode==5)p.ctrl=0x833;
        if(mode!=6)p.ctrl=p.ctrl&~1u;
        unsigned ev=mode==7?0x40:mode==8?0x1042:mode==9?0xc2:0x42;
        bool ok=t.complete(ev,c,done,0x1234,1,&report);
        assert(!done);
        if(mode && mode!=10){assert(!ok && !t.arm(p,0));continue;}
        assert(ok && t.arm(p,0) && !p.size && p.ctrl==0x843);
        assert(finish(mode==10)==(mode==0) && done==(mode==0));
    }
}
