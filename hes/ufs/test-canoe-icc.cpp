#include "canoe_icc.h"
#include <cassert>
#include <cstring>
#include <cstdio>
using namespace hesufs;
int main(){
    uint8_t db[512]{};
    auto put=[&](unsigned at,unsigned v){for(unsigned i=0;i<4;i++)db[at+i]=v>>(8*i);};
    put(4,0x0c0330db);put(8,5);put(12,(7<<16)+168);
    const char *names[]={"SN2","SN0","SH1","SH0","ACV","MC0","CN0"};
    for(unsigned i=0;i<7;i++){
        unsigned e=144+24*i,a=312+8*i;
        memcpy(db+e,names[i],3);
        put(e+16,0x50000+i*4);put(e+20,8+(8*i<<16));
        put(a,1000000);put(a+4,8+((i%3)<<16));
    }
    CanoeIcc v;
    assert(v.parse(db,sizeof db) && v.plan(0x05050202));
    unsigned expected[]={2918,2918,1,2918,2,11673,1};
    assert(!memcmp(expected,v.target,sizeof expected));
    unsigned other[]={0,5000,2,1u<<14,1,0,8};
    CanoeIcc::Command commands[7]{};
    assert(v.compose(other,true,commands));
    unsigned check[]={2918,5000,3,(1u<<14)|2918,3,11673,9};
    for(unsigned j=0;j<7;j++){
        auto c=commands[j];
        assert((c.data&0xfffffff)==check[c.index]);
        assert(c.address==0x50000+c.index*4 && (c.data&(1<<29)));
        if(j)assert(c.group>=commands[j-1].group);
        assert(bool(c.data&(1<<30))==(j==6 || c.group!=commands[j+1].group));
    }
    assert(v.compose(other,false,commands));
    for(auto c:commands)assert((c.data&0xfffffff)==other[c.index]);
    assert(!v.plan(0x04040202) && !v.compose(other,true,commands));
    assert(v.error==v.BadGear && v.plan(0x05050202) && !v.error);
    assert(!v.parse(nullptr,0) && v.error==v.BadHeader);
    put(8,4);assert(!v.parse(db,sizeof db) && v.error==v.NoBcm);
    put(8,5);db[144]='X';
    assert(!v.parse(db,sizeof db) && v.error==v.Missing && v.found==126);
    db[144]='S';
    for(unsigned i=0;i<7;i++){
        put(312+8*i,0);put(316+8*i,(i%3)<<16);
        if(i==2 || i==4 || i==6){
            assert(v.parse(db,sizeof db) && v.plan(0x05050202));
            assert(!memcmp(expected,v.target,sizeof expected));
        }else{
            assert(!v.parse(db,sizeof db) && v.error==v.BadScale);
            put(312+8*i,1000000);assert(!v.parse(db,sizeof db) && v.error==v.BadScale);
            put(316+8*i,8+((i%3)<<16));
        }
    }
    put(144+16,0x40000);assert(!v.parse(db,sizeof db) && v.error==v.BadEntry);
    put(144+16,0x50000);
    // A duplicate after all seven matches must still prevent any transaction.
    put(8,(16<<16)+5);put(12,(8<<16)+208);
    memmove(db+352,db+312,56);memmove(db+160,db+144,168);memcpy(db+328,db+160,24);
    assert(!v.parse(db,sizeof db) && v.error==v.BadEntry && v.found==127 && !v.plan(0x05050202));
    memmove(db+144,db+160,168);memmove(db+312,db+352,56);
    put(8,5);put(12,(7<<16)+168);
    for(unsigned i=0;i<368;i++)assert(!v.parse(db,i));
    put(312,0);assert(!v.parse(db,sizeof db));
    put(312,1);assert(v.parse(db,sizeof db) && v.plan(0x05050202) && v.target[0]==16383);
    put(144+24+16,0x50000);assert(!v.parse(db,sizeof db));
    assert(!v.compose(other,true,commands));
    puts("ICC: command DB bounds, seven active votes, shared floors, VCD order and release OK");
}
