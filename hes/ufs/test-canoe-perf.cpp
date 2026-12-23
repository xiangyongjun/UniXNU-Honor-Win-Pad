#include "canoe_perf.h"
#include <cassert>
#include <cstdio>
using namespace hesufs;
struct Firmware {
    unsigned ram[32]{},level[2]{2,2},writes=0,rings=0;
    bool lost=false,mismatch=false,deny=false;
    Firmware(){ram[1]=1;}
    unsigned read(unsigned off){assert(off<128);return ram[off/4];}
    void write(unsigned off,unsigned v){assert(off<128);ram[off/4]=v;}
    void delay(unsigned){}
    void ring(){
        ++rings;
        assert(!ram[1] && !ram[4] && ((ram[6]>>10)&255)==0x13);
        if(lost)return;
        unsigned msg=ram[6]&255,d=ram[7],start=ram[8],n=0;
        auto r=ram+8;
        ram[1]=1;ram[7]=0;
        if(mismatch)ram[6]^=1u<<18;
        switch(msg){
        case 0:r[0]=4u<<16;n=1;break;
        case 1:r[0]=2;n=1;break;
        case 3:r[0]=0xc0000000u|(d?0:1u<<25);r[1]=100;r[2]=4000000;r[3]=8;n=8;break;
        case 4:
            assert(start==0 || start==4);
            r[0]=4+((4-start)<<16);n=21;
            for(unsigned j=0;j<4;j++){
                unsigned code=start+j+1;
                r[1+j*5]=code;r[4+j*5]=code*500000;r[5+j*5]=code;
            }
            break;
        case 6:r[0]=d?6:8;r[1]=1;n=2;break;
        case 7:if(deny && d==1)ram[7]=~0u;else{level[d]=start;++writes;}break;
        case 8:r[0]=level[d];n=1;break;
        default:assert(false);
        }
        ram[5]=8+n*4;
    }
};
int main(){
    CanoeGovernor g;
    assert(!g.select(false,0,700,false));
    assert(g.select(false,1,700,false)==2);
    for(int i=0;i<4;++i)assert(g.select(false,0,700,false)==2);
    assert(!g.select(false,0,700,false));
    assert(g.select(false,1,700,false)==2);
    assert(!g.select(false,0,700,true) && !g.select(false,0,700,false));
    assert(g.select(false,1,700,false)==2);
    assert(!g.select(false,0,850,false) && !g.select(false,0,700,false));
    assert(g.select(false,1,700,false)==2);
    assert(!g.select(true,128,700,false));
    assert(g.select(true,129,700,false)==1);
    assert(g.select(true,64,700,false)==1);
    assert(!g.select(true,63,700,false));
    assert(!g.select(false,1,850,false) && !g.select(false,1,800,false));
    assert(g.select(false,1,740,false)==2 && !g.select(false,1,-1000,false));
    assert(!g.select(true,200,700,true));
    Firmware io;CanoePerf p;
    assert(p.probe(io));
    for(unsigned i=0;i<2;i++)assert(p.update(io,i,g.khz(2,i)));
    assert(io.level[0]==8 && io.level[1]==6);
    for(unsigned i=0;i<2;i++)assert(p.update(io,i,g.khz(1,i)));
    assert(io.level[0]==4 && io.level[1]==5);
    io.level[1]=3;
    assert(p.update(io,0,0) && p.update(io,1,0));
    assert(io.level[0]==2 && io.level[1]==3 && io.writes==5);
    for(unsigned i=0;i<3;i++){
        Firmware f;CanoePerf q;
        if(i==0)f.lost=true;
        if(i==1)f.mismatch=true;
        if(i==2)f.ram[1]=0;
        assert(!q.probe(f) && !q.probe(f) && f.rings==(i==2?0:1) && !f.writes);
    }
    Firmware denied;CanoePerf r;denied.deny=true;
    assert(r.probe(denied) && !r.apply(denied,2) && r.error==0x307 && denied.writes==2 && denied.level[0]==2);
    puts("PDP SCMI: both OPP encodings, pagination, limits, restore, hysteresis, thermal guard, denied and lost transfers OK");
}
