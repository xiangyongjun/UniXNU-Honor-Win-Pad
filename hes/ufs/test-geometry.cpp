#include "geometry.h"
#include <cassert>
int main(){
    hesufs::Geometry g={0x1521,1,0,0};
    assert(g.summary()==0x302428);
    auto b=g;
    assert(g.same(b));
    b.tcr=1;assert(!g.same(b));
    g.id2=0x521;assert(!g.summary());
    g.id2=0xffffffff;assert(!g.summary());
    g.id2=0x1000;assert(g.summary()==0x202020);
}
