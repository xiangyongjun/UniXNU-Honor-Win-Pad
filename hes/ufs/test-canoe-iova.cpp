#include "canoe_iova.h"
#include <cassert>
#include <cstdio>
using namespace hesufs;
struct Fixture {
    alignas(4096) uint64_t p[4][512]{};
    Tables t;
    CanoeIova window;
    unsigned calls=0,drop=0;
    Fixture(){
        Tables::Page pages[4];
        for(unsigned i=0;i<4;i++)pages[i]={p[i],0x400000+4096*i};
        assert(t.build(pages,4,40,36,0x100000000ull));
        uint64_t base=t.window()+Aperture::length();
        assert(!window.attach(t,base,CanoeIova::bytes,0xffffffffull));
        assert(window.attach(t,base,CanoeIova::bytes,0xffffffffffull));
    }
    bool mapClientPages(uint64_t a,const CanoePool::Scatter &s){
        return t.mapCoherentPages(a,s.pa,s.count);
    }
    bool update(uint64_t a,size_t n,bool remove){
        return t.update(a,n,remove,[&](uint64_t,size_t){return ++calls!=drop;});
    }
    bool commit(uint64_t a,size_t n){return update(a,n,false);}
    bool unmapAndDrain(uint64_t a,size_t n){return update(a,n,true);}
};
int main(){
    Fixture f;
    CanoeIova::Lease token[16]{},current{};
    uint64_t pa=0;
    for(unsigned tag=0;tag<16;tag++){
        CanoePool::Scatter s;
        for(unsigned i=0;i<28;i++)assert(s.append(0x240000000ull+tag*0x100000+8192*i,0xbf580000));
        assert(f.window.map(f,tag,s,token[tag])==CanoeIova::Mapped);
        for(unsigned i=0;i<28;i++)
            assert(f.t.translateRW(token[tag].bus+i*4096,pa) && pa==s.pa[i]);
    }
    for(unsigned i=16;i--;){
        assert(!f.window.release(f,i,{token[i].bus+4096,token[i].generation},true));
        assert(f.window.release(f,i,token[i],true));
        assert(!f.t.translateRW(token[i].bus,pa));
    }
    CanoePool::Scatter s;
    s.count=2;s.pa[0]=0x200000000ull;s.pa[1]=s.pa[0];
    assert(f.window.map(f,0,s,current)==CanoeIova::Unavailable && !current.bus);
    assert(f.calls==32 && !f.t.translateRW(token[0].bus,pa));
    // Identical bitmap positions, distinct physical pages. A late alias
    // with a live lease must not install even the first destination page.
    s.pa[1]=s.pa[0]+(1ull<<32);
    assert(f.window.map(f,1,s,current)==CanoeIova::Mapped);
    auto kept=current;
    s.pa[0]+=4096;
    assert(f.window.map(f,0,s,current)==CanoeIova::Unavailable && f.calls==33);
    assert(!f.t.translateRW(token[0].bus,pa));
    assert(f.t.translateRW(kept.bus+4096,pa) && pa==s.pa[1]);
    assert(f.window.release(f,1,kept,true));
    s.pa[0]=s.pa[1]=0x200000000ull;
    s.pa[1]+=8192;
    assert(f.window.map(f,0,s,current)==CanoeIova::Mapped);
    assert(current.bus==token[0].bus && current.generation!=token[0].generation);
    assert(!f.window.release(f,0,token[0],true));
    assert(f.t.translateRW(current.bus,pa) && pa==s.pa[0]);
    assert(f.window.release(f,0,current,true));
    for(unsigned i=0;i<=2;i++){
        Fixture x;x.drop=i;
        auto result=x.window.map(x,0,s,current);
        if(i==1)assert(result==CanoeIova::Quarantined);
        else assert(result==CanoeIova::Mapped && !x.window.release(x,0,current,i!=0));
        assert(x.window.map(x,1,s,current)==CanoeIova::Unavailable);
    }
    puts("Strict IOVA: 448 pages, reverse release, alias rollback, lost CQ and TLB timeout OK");
}
