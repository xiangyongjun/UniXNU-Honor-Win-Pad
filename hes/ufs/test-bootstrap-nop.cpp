#include "bootstrap_nop.h"
#include "mock-mapping.h"
#include <cassert>
using namespace hesufs;
struct Fake {
    unsigned fault, calls=0;
    NopEvents exchangeSlotZero(const Memory &m){
        ++calls;
        auto *d=m.pool[Transfer].cpu,*q=m.pool[Management].cpu;
        const uint32_t expected[]={0x11000000,0,15,0,0x18000,1,0x800400,0x4800000};
        for(unsigned i=0;i<8;i++)assert(get32(d+4*i)==expected[i]);
        for(unsigned i=0;i<4608;i++)assert(!q[i]);
        assert(q[4608]==0xaa);
        NopEvents e{1,1,1,true,true,false};
        auto *p=q+512;
        put32(d+8,0);
        p[0]=0x20;
        switch(fault){
        case 1:e.submitted=2;break;
        case 2:e.completed=0;break;
        case 3:e.returnedCount=2;break;
        case 4:e.irq=false;break;
        case 5:e.callback=false;break;
        case 6:e.busy=true;break;
        case 7:put32(d+8,15);break;
        case 8:p[0]=0x36;break;
        case 9:p[3]=1;break;
        default:if(fault>=10){
            constexpr unsigned offsets[]={1,6,7,8,10,11};
            p[offsets[fault-10]]=1;
        }
        }
        return e;
    }
};
int main(){
    for(unsigned i=0;i<16;i++){
        Ops ops;
        Mapping<Ops> mapping{ops};
        Memory m{};
        Domain domain{0x60,1,true,true,true,true,true,0xfffffffff};
        assert(prepare(mapping,m,domain));
        __builtin_memset(m.pool[Management].cpu,0xaa,4609);
        Fake f{i};
        assert(issueBootstrapNop(f,m).valid()==(i==0));
        assert(!issueBootstrapNop(f,m).valid());
        assert(f.calls==1 && ops.live==28);
    }
}
