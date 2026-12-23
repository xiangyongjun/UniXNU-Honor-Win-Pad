#include "canoe_latency.h"
#include <cassert>
#include <cstdio>
using namespace hesufs;
int main(){
    CanoeLatency l;
    uint64_t slot=0;
    l.hint=844;
    for(unsigned n=0;n<100;n++){
        l.set(slot,true);
        assert(slot==844 && l.stats[l.active]==44);
        l.set(slot,false);
        assert(!slot && !l.stats[l.active]);
    }
    assert(l.stats[l.windows]==100);
    assert(l.delayUs(3,true)==1 && l.delayUs(4,true)==44);
    assert(l.delayUs(31,false)==4 && l.delayUs(32,false)==44);
    assert(l.delayUs(63,true)==44 && l.delayUs(64,false)==1000);
    puts("UFS WFE acquire, release and CQ deadlines OK");
}
