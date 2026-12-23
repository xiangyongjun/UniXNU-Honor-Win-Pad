#include "passive_link.h"
#include <cassert>
using namespace hesufs;
int main(){
    uint32_t hc[1024]{},gr[1024]{};
    hc[0]=0xd5c7031f;hc[2]=0x400;hc[12]=0x10f;hc[13]=1;hc[24]=1;
    hc[20]=0xc2385000;hc[28]=0xc2386000;hc[8]=0x400;
    gr[0]=0x002d0406;gr[8]=0x4c017e74;gr[9]=0x60000051;gr[10]=0x5211;gr[512]=0x80000060;
    LateHci late{hc[20],hc[28]};
    const unsigned offsets[]={8,0,0x30,0x18,0x34,0x300,0x60,0x80,0x58,0x78,0x24,0x20,
                              0x50,0x54,0x70,0x74};
    for(unsigned fault=0;fault<=32;++fault){
        unsigned n=0;
        auto diff=late.compare([&](unsigned off){
            assert(n<32 && off==offsets[n%16]);
            return hc[off/4] ^ unsigned(n++==fault);
        });
        assert(n==32 && diff==(fault==32?0u:1u<<fault));
    }
    auto blocked=[](unsigned)->unsigned{assert(false);return 0;};
    assert(LateHci{}.compare(blocked)==0xffffffffu);
    late.task+=4096;
    assert(late.compare(blocked)==0xffffffffu);
    Inventory inv{};
    auto read=[&](unsigned o){return gr[o/4];};
    auto report=[&](){return PassiveLink::evidence(inv.inspect(read,true),hc[20],hc[28]);};
    assert(report()==0x01000006);
    gr[513]=0x80000040;gr[769]=2;
    assert(report()==0x0201020f);
    gr[769]=0;assert(report()==0x0201000c);
    gr[769]=2;hc[28]+=4096;assert(report()==0x0201020b);
    hc[28]-=4096;gr[513]=gr[769]=0;
    PassiveLink link{};
    unsigned raw[2]={};
    auto take=[&](unsigned pass){
        auto r=link.capture(pass,[&](unsigned o){return hc[o/4];},read,
            hc[20],hc[28],0x1f000,0xa9f00e0,0x400,0x400,true);
        return pass==2?link.peer(r,raw):0;
    };
    take(1);assert(!take(2));
    gr[627]=0x80020800;gr[883]=2;
    take(1);assert(take(2)==115 && raw[0]==0x80020800 && raw[1]==2);
    take(1);gr[883]=1;assert(!take(2) && !raw[0] && !raw[1]);
    gr[513]=0x80000040;gr[769]=3;
    take(1);assert(!take(2));
    gr[513]=gr[769]=gr[627]=gr[883]=0;
    auto check=[&](unsigned pass,unsigned prior=0x400,bool stable=true){
        return link.capture(pass,[&](unsigned o){return hc[o/4];},
            [&](unsigned o){return gr[o/4];},hc[20],hc[28],0x1f000,0xa9f00e0,0x400,prior,stable).status;
    };
    assert(check(1)==LinkHandoff::unowned);
    assert(check(2)==LinkHandoff::unowned);
    assert(check(1,0x400,false)==LinkHandoff::changed);
    assert(check(2)!=LinkHandoff::unowned);
    assert(check(1)==LinkHandoff::unowned);
    hc[28]+=1024;
    assert(check(2)==LinkHandoff::changed);
    assert(check(1,0)==LinkHandoff::changed);
    assert(check(2)!=LinkHandoff::unowned);
    assert(check(1)==LinkHandoff::unowned);
    hc[8]=0;
    assert(check(2,0)==LinkHandoff::changed);
    hc[8]=0x400;hc[22]=1;
    assert(check(1)!=LinkHandoff::unowned);
    hc[22]=0;gr[768]=1;
    assert(check(1)==LinkHandoff::route);
}
