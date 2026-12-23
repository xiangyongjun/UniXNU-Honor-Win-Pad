#include "../usb/control160.h"
#include <cassert>
#include <cstdio>
#include <cstring>
using C=hesusb::Control160;
int main(int argc,char **){
    C c;
    uint32_t words[]={0xa9,0x80007,3,6144,0x88888,0,0,0x280,0x40400,13};
    Report154 rec(words,159);
    auto req=[&](unsigned q,unsigned v,unsigned n,unsigned i=0){
        uint8_t s[]={uint8_t(q>>8),uint8_t(q),uint8_t(v),uint8_t(v>>8),uint8_t(i),uint8_t(i>>8),uint8_t(n),uint8_t(n>>8)};
        return c.setup(s,8,0x1234,0x5678,&rec);
    };
    auto read=[&](){return req(0xc05a,0x4845,96);};
    assert(read().action==C::stall && req(9,1,0).action==C::stall);
    for(unsigned n=0;n<=65535;n++){
        auto d=req(0x8006,256,n);
        assert(d.size==(n<18?n:18));
    }
    assert(req(5,128,0).action==C::stall);
    assert(req(5,12,0).action==C::status);
    c.complete(false);assert(!c.address);
    req(5,12,0);req(0x8006,256,8);c.complete(true);assert(!c.address);
    req(5,12,0);c.complete(true);assert(c.address==12);
    assert(req(0x8006,512,9).size==9 && req(0x8006,512,255).size==18);
    assert(req(0x8006,1536,10).size==10 && req(0x8006,1792,18).bytes[1]==7);
    req(9,1,0);c.complete(true);
    assert(req(0x8008,0,1).bytes[0]==1 && req(5,1,0).action==C::stall);
    assert(req(0xc05a,0x4845,95).action==C::stall && req(0xc05a,0x4845,96,1).action==C::stall);
    auto r=read();assert(r.size==96 && !memcmp(r.bytes,rec.text,96));
    if(argc>1)fwrite(r.bytes,1,r.size,stdout);
    req(9,0,0);c.complete(true);assert(read().action==C::stall);
    req(9,1,0);c.reset();c.complete(true);assert(!c.address && read().action==C::stall);
}
