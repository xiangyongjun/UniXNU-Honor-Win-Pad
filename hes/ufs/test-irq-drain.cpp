#include "irq_drain.h"
#include <cassert>
using namespace hesufs;
int main(){
    constexpr unsigned bit=1u<<9;
    for(unsigned fault=0;fault<=8;++fault){
        unsigned reads=0;
        bool idle=idle297([&](unsigned off){
            unsigned step=reads%4;
            assert(off==(step?0x24+step*0x100:0xa4));
            bool flip=++reads==fault;
            return (bit<<1) | (((step==0)!=flip)?bit:0u);
        });
        assert(idle==(fault==0) && reads==(fault?fault:8));
    }
    for(unsigned fault=0;fault<12;fault++){
        unsigned reads=0,checks=0,ticks=0;
        auto read=[&](unsigned off){
            const unsigned offsets[]={0xa4,0x124,0x224,0x324};
            unsigned step=reads%4,pass=reads++/4;
            assert(off==offsets[step]);
            if(!step)return fault==1?0u:bit;
            if(fault==step+1)return bit;
            if(fault==5 && pass==1 && step==3)return bit;
            if(fault==6 && pass==0 && step==2)return bit;
            return bit<<1;
        };
        auto clock=[&]()->uint64_t{
            ++ticks;
            if(fault==7 || (fault==8 && ticks==3))return 10;
            return 1;
        };
        auto current=[&](){return ++checks!=fault-8;};
        bool ok=drain297(10,read,clock,current);
        assert(ok==(fault==0 || fault==5 || fault==6));
        if(fault==5)assert(reads==16);
        if(fault==6)assert(reads==12);
        if(fault>=2 && fault<=4)assert(reads==4096*4);
        if(fault==7 || fault==9)assert(!reads);
    }
}
