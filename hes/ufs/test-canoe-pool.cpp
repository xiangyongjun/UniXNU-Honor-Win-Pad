#include "canoe_pool.h"
#include <cassert>
using namespace hesufs;
int main(){
    CanoePool direct;
    for(unsigned i=0;i<16;i++)
        assert(direct.submit(28*i,28,0x200000000ull+i*0x20000)==15-i);
    assert(direct.submit(0,1)==direct.slots);
    for(unsigned i=0;i<16;i++){
        auto id=direct.take();
        assert(id==15-i);
        direct.finish(id,direct.slots,true);
        if(id<4)direct.release(id);
    }
    for(unsigned i=0;i<4;i++)assert(direct.submit(500+28*i,28)==i);
    assert(direct.submit(1,1)==direct.slots);
    CanoePool p;
    assert(p.submit(1,0)==p.slots && p.submit(1,29)==p.slots);
    for(unsigned i=0;i<10000;i++){
        for(unsigned j=0;j<4;j++)assert(p.submit(100+j,28)==j);
        assert(p.submit(1,1)==p.slots);
        assert(p.take()==0 && p.take()==1);
        p.finish(0,1,true);
        assert(p.take()==2 && p.take()==3 && p.take()==p.slots);
        p.finish(2,3,true);
        for(unsigned j=0;j<4;j++)p.release(j);
    }
    assert(p.submit(1,1)==0 && p.take()==0);
    p.finish(0,p.slots,true);
    CanoePool quarters;
    for(unsigned i=0;i<16;i++){
        assert(quarters.submit(i*7,7)==i && quarters.take()==i);
        for(unsigned j=0;j<i;j++){
            auto x=quarters.offset(i),y=quarters.offset(j);
            assert(x+7*4096<=y || y+7*4096<=x);
        }
    }
    assert(quarters.submit(200,1)==quarters.slots);
    CanoePool split;
    for(unsigned i=0;i<6;i++)assert(split.submit(100+i*14,14)==i && split.take()==i);
    split.finish(0,1,true);split.release(0);split.release(1);
    assert(split.submit(500,28)==split.slots);
    split.finish(4,5,true);
    assert(split.submit(500,28)==split.slots);
    split.release(4);assert(split.submit(500,28)==0);
    split.release(5);assert(split.submit(528,28)==1);
    assert(p.submit(2,1)==1 && p.take()==1 && p.submit(3,1)==2);
    p.finish(1,p.slots,false);
    assert(p.job[0].state==p.Ready && p.job[2].state==p.Poison);
    p.release(0);assert(p.submit(1,1)==p.slots && p.take()==p.slots);
}
