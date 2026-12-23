#include "../usb/reset173.h"
#include <cassert>
int main(){
    for(unsigned mode=0;mode<13;mode++){
        uint32_t d[1024]{},g[1024]{},cb[1024]{};
        d[72]=0x33313130;d[68]=0x102004;d[451]=0x420004;
        d[515]=0x406;d[256]=0x12340000;
        g[8]=0x4c017e74;g[9]=0x60000051;g[10]=0x5211;g[0]=0x002d0406;
        g[512]=0x80000060;g[515]=0x40;g[771]=0x20003;
        cb[0]=0xe0;cb[22]=0x400;
        hesusb::Preflight172 u;
        auto read=[&](unsigned off){return d[off/4];};
        u.sample(read,true);u.sample(read,false);
        assert(u.flags==0x110);
        if(mode==1)g[515]|=0x80000000;
        if(mode==2)g[513]=0x80000042,g[769]=3;
        if(mode==3)cb[0]=0xe1;
        if(mode==4)d[449]=0x80000000;
        if(mode==5)d[258]=4096;
        if(mode==6)d[456]=1;
        if(mode==7)d[451]=0;
        if(mode==8)d[515]=0;
        auto ctl=d[449];
        unsigned elapsed=0;
        hesusb::Reset173 r;
        r.run(u,d,g,cb,[]{},[&](unsigned ms){
            elapsed+=ms;
            if(ms==20){
                assert(d[449]==0x40000000);
                if(mode==9)return;
                d[449]=mode==10?~0u:0;
                d[515]=0;d[256]=0;
            }
            if(mode==11 && ms==50)g[515]|=0x80000000;
            if(mode==12 && ms==2)d[515]=0x400;
        });
        if(!mode)assert(r.stage==6 && elapsed==72 && !u.flags);
        else if(mode<=8)assert(r.stage==1 && !elapsed && ctl==d[449]);
        else if(mode==9)assert(r.stage==2 && elapsed==200);
        else if(mode==10)assert(r.stage==3 && elapsed==20);
        else if(mode==11)assert(r.stage==4 && elapsed==70);
        else assert(r.stage==5 && u.flags==18);
    }
}
