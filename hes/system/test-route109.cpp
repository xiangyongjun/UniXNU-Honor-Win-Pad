#include "route109.h"
#include <cassert>
#include <cstdio>
int main(){
    assert(devicePage(gr0Base) && devicePage(gr0Base|(4ULL<<56)));
    assert(!devicePage(gr0Base|1) && !devicePage(gr0Base+4096));
    assert(!devicePage(gr0Base|(0xffULL<<56)));
    uint32_t reg[1024]={};
    reg[8]=0x4c017e74; reg[9]=0x60000051; reg[0]=0x002d0406;
    unsigned calls=0, reads=0, scans=0, maps=0;
    bool fail=false, change=false;
    auto run=[&](unsigned allowed) {
        calls=reads=scans=maps=0;
        return compareRoute([&](){return maps++<allowed;},[&](unsigned off) {
            assert(off<4096 && !(off&3));
            assert(off==0 || off==0x20 || off==0x24 || off==0x48 ||
                   (off>=0x800 && off<0x800+116*4) || off==0xc04);
            ++reads;
            if(off>=0x800 && off<0xc00)++scans;
            return reg[off/4];
        },[&](){++calls;if(change)reg[513]=0x80000060;return fail?-1:0;});
    };
    assert(run(0)==0x4109f0ff00000000ULL && !reads && !calls);
    reg[9]++;assert(run(2)==0x4109e0ff00000000ULL && reads==2 && !calls);reg[9]--;
    reg[18]=1;assert(run(2)==0x410920ff002d0406ULL && !calls);reg[18]=0;
    assert(run(2)==0x410944ff002d0406ULL && calls==1 && scans==232);
    assert(run(1)==0x41094ffe00000000ULL && calls==1 && scans==116);
    fail=true;assert(run(2)==0x41094dff002d0406ULL && calls==1 && scans==116);
    fail=false;change=true;assert(run(2)==0x410948fe002d0406ULL);
    change=false;assert(run(2)==0x41098801002d0406ULL);
    reg[769]=1<<16;assert(run(2)==0x41099901002d0406ULL);
    reg[513]=0;reg[512]=0x80000060;reg[768]=7;
    auto page=[](){return true;};
    auto read=[&](unsigned off){assert(off<4096 && !(off&3));return reg[off/4];};
    auto ok=[](){return 0;};
    assert(compareRoute<Report::Smr>(page,read,ok)==0x410a880080000060ULL);
    assert(compareRoute<Report::S2cr>(page,read,ok)==0x410b880000000007ULL);
    reg[512]=0;
    assert(compareRoute<Report::Smr>(page,read,ok)==0x410944ff002d0406ULL);
    reg[512]=0x80000060;reg[768]=0;
    // HES KBL observations. Only slot 0 and CBAR.TYPE were logged.
    assert(compareRoute(page,read,ok)==0x41098800002d0406ULL);
    assert(compareRoute<Report::S2cr>(page,read,ok)==0x410b880000000000ULL);
    HesRoute s={};
    assert(hesRoute(s,read)==8);
    auto map=[](uint64_t p){return p==0x15001000 || p==0x15080000;};
    unsigned extra=0;
    uint32_t sctlr=0x0a9f00e0;
    auto mode=[&](unsigned off)->uint32_t{
        ++extra;
        if(off==0x1000)return 1U<<16;
        if(off==0x80000)return sctlr;
        assert(off==0 || off==0x48 || off==0x800 || off==0xc00);
        return read(off);
    };
    assert(bankMode(s,[](uint64_t p){return p==0x15001000;},mode)==0x410c000000000002ULL && !extra);
    s.s2cr=1;
    assert(bankMode(s,map,mode)==0x410c000000000001ULL && !extra);
    s.s2cr=0;
    assert(bankMode(s,map,mode)==0x410c88010a9f00e0ULL && extra==8);
    sctlr=0x1067;
    assert(bankMode(s,map,mode)==0x410c880100001067ULL);
    reg[512]=0;
    assert(bankMode(s,map,mode)==0x410c000000000003ULL);
    puts("D109 mapping, sampling, read failure and comparison tests passed");
}
