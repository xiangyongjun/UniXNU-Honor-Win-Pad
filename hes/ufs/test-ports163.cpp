#include "../usb/ports163.h"
#include <cassert>
using namespace hesusb;
static unsigned fences;
int main(){
    alignas(4096) uint32_t regs[1024]{};
    Trb162::Page p{};
    uint32_t words[10]{};
    Report154 report(words,159);
    bool owned=true;
    Ports163 port{regs,p,report,0x1234,1,&owned,
        [](void *ctx,volatile uint32_t *,Trb162::Page *){return *static_cast<bool*>(ctx);},
        [](){++fences;},[](){}};
    for(unsigned d=0;d<2;d++){
        for(unsigned i=0;i<3;i++){
            regs[(0x808+16*d-4*i)/4]=~0u;
            assert(port.writeParam(d,i,i==1?Trb162::bus:0));
        }
        uint32_t val=0;
        assert(port.writeCmd(d,0x406) && port.readCmd(d,val) && val==0x406);
    }
    assert(fences==20);
    assert(!port.writeCmd(2,0x406) && !port.writeCmd(0,0x408) &&
           !port.writeParam(1,3,0) && !port.writeParam(0,1,0));
    owned=false;
    assert(!port.writeCmd(0,0x406) && !port.writeParam(1,0,0) && fences==20);
    for(unsigned i=0;i<1024;i++)
        assert(regs[i]==((i==513 || i==517)?Trb162::bus:(i==515 || i==519)?0x406u:0u));
}
