#include "mock-mapping.h"
int main(){
    Domain d={0x60,1,true,true,true,true,true,0xfffffffff};
    for(unsigned i=0;i<32;i++){
        Ops ops;ops.fail=i;Mapping<Ops> p{ops};Memory m{};
        bool ok=prepare(p,m,d);
        assert(ok==(i==28 || i==29));
        if(ok)for(unsigned k=Count;k;k--)p.release(m.pool[k-1],rounded(k-1));
        assert(!ops.pages && !ops.live && !ops.held);
    }
    Ops ops;ops.fail=3;ops.drain=false;Mapping<Ops> p{ops};Memory m{};
    assert(!prepare(p,m,d) && ops.held==1 && ops.pages==24 && ops.live==3);
}
