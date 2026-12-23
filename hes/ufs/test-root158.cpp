#include "root158.h"
#include <cassert>
using namespace hesufs;
struct Bus:ContextIO {
    alignas(4096) uint32_t attrs[1024]{}, bank[1024]{};
    unsigned mode=0,writes=0;
    uint64_t first=0;
    bool isolated=false;
    Bus(unsigned fault):mode(fault){
        attrs[3]=0x100ff;attrs[515]=1;bank[0]=0xe0;bank[4]=0x60;bank[22]=0x400;
        assert(bindPages(3,attrs,bank));
        if(mode==2)bank[0]|=1;
        if(mode==3)bank[8]=1;
        if(mode==4)bank[22]|=2;
    }
    bool ownsDetachedUsb3(Bus &b,const Tables&,uint64_t){
        return this==&b && mode!=1 && !(mode==5 && writes);
    }
    void quarantineUsb3(){isolated=true;}
    void writeContext64(unsigned off,uint64_t value){
        assert(off==0x20 && !isolated);
        ++writes;
        if(writes==1)first=value;
        if(mode==6)value=uint32_t(value);
        if(mode==7 && writes==2)return;
        if(mode==8 && writes==1)bank[0]|=1;
        ContextIO::writeContext64(off,value);
    }
};
int main(){
    for(unsigned hi=0;hi<16;hi++)for(unsigned fault=0;fault<12;fault++){
        alignas(4096) uint64_t storage[4][512]{};
        Tables::Page pages[4];
        uint64_t root=(uint64_t(hi)<<32)|0x81234000u;
        for(unsigned j=0;j<4;j++)pages[j]={storage[j],root+j*4096};
        Tables t;
        uint64_t event=root+0x10000;
        assert(t.build(pages,4,40,36,0xa0000000));
        if(fault!=9)assert(t.mapCoherentRW(0xa0000000,event));
        if(fault==10)assert(t.mapCoherentRW(0xa0001000,event+4096));
        Bus b(fault);
        auto result=Root158::probe(b,b,t,event+(fault==11?4096:0));
        if(!fault || fault==6){
            assert(result==(!fault?Root158::restored:Root158::mismatch));
            assert(!b.isolated && b.writes==2 && !b.readContext64(0x20));
            assert(b.first==((3ULL<<48)|root));
        }else if(fault==5 || fault==7 || fault==8){
            assert(result==Root158::quarantine && b.isolated && b.writes==(fault==7?2u:1u));
        }else assert(result==Root158::denied && !b.writes && !b.isolated);
    }
}
