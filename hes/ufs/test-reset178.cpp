#include "../usb/reset178.h"
#include <cassert>
int main(){
    constexpr unsigned bus=0xa0000000;
    for(unsigned mode=0;mode<14;++mode){
        uint32_t d[1024]{},g[1024]{},cb[1024]{};
        d[72]=0x33313130;d[68]=0x102004;d[451]=0x420004;
        d[449]=mode==1?0:0xf00000;
        g[8]=0x4c017e74;g[9]=0x60000051;g[10]=0x5211;g[0]=0x002d0406;
        g[512]=0x80000060;g[515]=0x40;g[771]=0x20003;
        cb[0]=0xe0;cb[22]=0x400;
        hesusb::Preflight172 u;
        auto read=[&](unsigned off){return d[off/4];};
        u.sample(read,true);u.sample(read,false);
        if(mode==2)d[258]=4096;
        if(mode==3)g[515]|=0x80000000;
        if(mode==4)d[256]=1;
        hesusb::Reset178 r;
        unsigned writes=0;
        r.run(u,d,g,cb,[&]{
            if(d[256]==bus){
                assert(!d[257] && (d[258]==0 || d[258]==0x80001000u) && !d[456]);
                if(d[258]){
                    if(mode==10)d[258]=0;
                    if(mode==11)d[259]=4;
                    if(mode==12)d[258]=4096;
                    if(mode==13)d[451]=0;
                }
                if(++writes==1){
                    if(mode==6)d[256]=123;
                    if(mode==7)g[515]|=0x80000000;
                }
            }else if(writes && mode==8)d[256]=bus;
        },[&](unsigned ms){
            assert(ms==2 && !d[256] && !d[258]);
            if(mode==9)d[449]=0;
        },mode==5?bus+4096:bus);
        if(mode<2)assert(r.probe==4 && r.sizeRead==0x80001000u && !r.sizeRestore && r.observed==bus && !r.restored && !d[256]);
        else if(mode<=5)assert(!writes && !r.probe);
        else if(mode==6)assert(r.probe==1 && d[256]==123);
        else if(mode==7 || mode==8)assert(r.probe==(mode==7?2u:6u) && d[256]==bus);
        else if(mode==11)assert(r.probe==6 && !d[258] && d[259]==4);
        else if(mode==13)assert(r.probe==5 && d[451]==0);
        else assert(r.probe==3 && r.mask && !d[256]);
    }
}
