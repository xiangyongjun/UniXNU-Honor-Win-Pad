#include "../package/HesBoard.h"
#include <cassert>
#include <cstdio>
int main() {
    using namespace hes;
    assert(framebuffer(splash,width,height,5760,5760*height,32,0));
    assert(framebuffer(splash,width,height,5888,0,32,0));
    assert(!framebuffer(splash,width,height,5759,0,32,0));
    assert(!framebuffer(splash,width,height,5760,1000,32,0));
    assert(!framebuffer(splash,width,height,UINT64_MAX-3,0,32,0));
    assert(!framebuffer(end-4,width,height,5760,0,32,0));
    assert(!framebuffer(splash,3392,2400,13568,0,32,0));
    assert(!framebuffer(splash,width,height,5760,0,32,1));
    assert(valid(nullptr,0) && !valid(nullptr,1));
    HesFinger f[10]={};
    for(unsigned i=0;i<10;i++) f[i]={i,maxX,maxY};
    assert(valid(f,10) && !valid(f,11));
    f[9].id=8; assert(!valid(f,10));
    f[0].x++; assert(!valid(f,1));
    f[0]={0,0,maxY+1}; assert(!valid(f,1));
    assert(buttons(0,true,false)==0 && buttons(0,false,false)==4);
    assert(buttons(64,true,false)==8 && buttons(128,true,false)==0);
    assert(buttons(192,false,true)==14);
    Debounce d;
    assert(!d.update(4,0) && !d.update(0,8) && !d.update(4,10));
    assert(!d.update(4,24) && d.update(4,25) && !d.update(4,26));
    assert(!d.update(0,27) && d.update(0,42) && d.stable==0);
    puts("HES framebuffer, touch and key tests passed");
}
