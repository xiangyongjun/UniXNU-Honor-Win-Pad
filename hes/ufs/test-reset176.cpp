#include "../usb/reset176.h"
#include <cassert>
#include <initializer_list>
int main(){
    for(uint32_t profile : {0u,0x00f00000u,0x00100000u,0x00f00100u,0x00f80000u})
    for(unsigned mode=0;mode<21;mode++){
        uint32_t d[1024]{},g[1024]{},cb[1024]{};
        d[72]=0x33313130;d[68]=0x102004;d[451]=0x420004;
        d[515]=0x406;d[256]=0x12340000;
        g[8]=0x4c017e74;g[9]=0x60000051;g[10]=0x5211;g[0]=0x002d0406;
        g[512]=0x80000060;g[515]=0x40;g[771]=0x20003;
        cb[0]=0xe0;cb[22]=0x400;
        hesusb::Preflight172 u;
        auto read=[&](unsigned off){return d[off/4];};
        if(mode>=13){d[515]=0;d[257]=1;}
        d[449]=profile;
        u.sample(read,true);u.sample(read,false);
        assert(u.flags==(mode>=13?0x100:0x110));
        if(profile && profile!=0x00f00000){
            hesusb::Reset176 rejected;
            rejected.run(u,d,g,cb,[]{},[](unsigned){assert(false);});
            assert(rejected.stage==1 && rejected.mask==(1u<<14));
            assert(d[449]==profile && d[256]==0x12340000);
            continue;
        }
        if(mode==14)d[259]=4;
        if(mode==15)d[450]=1;
        if(mode==16)d[515]=0x400;
        if(mode==17)d[256]++;
        if(mode==18)g[515]|=0x80000000;
        auto addr=d[256];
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
        hesusb::Reset176 r;
        r.run(u,d,g,cb,[]{},[&](unsigned ms){
            elapsed+=ms;
            if(mode>=13){
                assert(ms==2 && d[449]==profile && !d[256] && !d[257]);
                if(mode==19)d[257]=1;
                if(mode==20)cb[0]=0xe1;
                return;
            }
            if(ms==20){
                assert(d[449]==(profile|0x40000000));
                if(mode==9)return;
                d[449]=mode==10?~0u:profile;
                d[515]=0;d[256]=0;
            }
            if(mode==11 && ms==50)g[515]|=0x80000000;
            if(mode==12 && ms==2)d[515]=0x400;
        });
        if(mode==1 || mode==18)assert(r.phase==1 && (r.mask&(1u<<2)));
        if(mode==2)assert(r.mask&(1u<<12));
        if(mode==3 || mode==20)assert(r.firstBad==0xe1 && r.mask==(1u<<8));
        if(mode==4)assert(r.ctlRaw==0x80000000 && (r.mask&(1u<<14)));
        if(mode==5)assert(r.mask&(1u<<17));
        if(mode==6)assert(r.mask&(1u<<16));
        if(mode==7)assert(!r.statusRaw && (r.mask&(1u<<15)));
        if(mode==8 || mode==15 || mode==16 || mode==17)assert(r.mask==(1u<<13));
        if(mode==14)assert(r.mask&(1u<<18));
        if(!mode)assert(r.stage==6 && elapsed==72 && !u.flags);
        else if(mode<=8)assert(r.stage==1 && !elapsed && ctl==d[449]);
        else if(mode==9)assert(r.stage==2 && elapsed==200);
        else if(mode==10)assert(r.stage==3 && elapsed==20);
        else if(mode==11)assert(r.stage==4 && elapsed==70);
        else if(mode==12)assert(r.stage==5 && u.flags==18);
        else if(mode==13)assert(r.stage==6 && r.cleared && elapsed==2 && !u.flags);
        else if(mode<=18)assert(!r.cleared && !elapsed && d[449]==profile && d[256]==addr && d[257]==1);
        else if(mode==19)assert(!r.cleared && r.stage==5 && u.flags==0x102);
        else assert(!r.cleared && r.stage==4);
    }
}
