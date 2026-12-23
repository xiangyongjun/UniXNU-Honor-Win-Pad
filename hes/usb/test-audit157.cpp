#include "audit157.h"
#include <cassert>
struct Mock{
 alignas(4096) uint64_t p[5][512]{};
 uint64_t pa[5]={0x100000000,0x200000000,0x300000000,0x400000000,0x500000000};
 bool physical(uint8_t *v,uint64_t &out){
    for(unsigned i=0;i<5;i++)if(v==(uint8_t*)p[i]){out=pa[i];return true;}
    return false;
 }
};
int main(){
 Mock m;
 m.p[0][0]=m.pa[1]|3;m.p[1][2]=m.pa[2]|3;m.p[2][256]=m.pa[3]|3;
 m.p[3][0]=m.pa[4]|0x0060000000000f47ULL;
 auto check=[&](hesusb::Audit157 &a,bool mapped){return a.verify(m,(uint8_t*)m.p,(uint8_t*)m.p[4],mapped);};
 for(unsigned i=0;i<2048;i++){
    hesusb::Audit157 a;
    auto &v=m.p[i/512][i%512];v^=1;
    assert(!check(a,true)&&a.bad==0x1000+i);
    v^=1;
 }
 hesusb::Audit157 a,b,c,d;
 assert(check(a,true)&&check(a,true)&&!check(a,false));
 assert(check(b,true)&&check(b,true));
 m.pa[4]=1ULL<<36;assert(!check(c,true));
 m.pa[4]=m.pa[0];assert(!check(d,true));
 m.pa[4]=0x500000000;m.p[3][0]=0;
 assert(check(b,false)&&b.pass==3&&b.checked==6144&&b.high==0x54321);
}
