#include "nop_rehearsal.h"
#include "mock-mapping.h"
int main(){
    Ops ops;
    Mapping<Ops> mapping{ops};
    Memory m{};
    Domain domain{0x60,1,true,true,true,true,true,0xfffffffff};
    PrivateNop transport;
    assert(!transport.run(m));
    assert(prepare(mapping,m,domain));
    auto *q=m.pool[Management].cpu;
    auto *d=m.pool[Transfer].cpu;
    q[4608]=0xab;
    for(unsigned i=0;i<32;++i){
        d[i]^=1;
        assert(!transport.run(m));
        d[i]^=1;
    }
    assert(transport.run(m)==7 && pristineLists(m));
    for(unsigned i=0;i<4608;i++)assert(!q[i]);
    assert(q[4608]==0xab);
    assert(ops.live==28);
}
