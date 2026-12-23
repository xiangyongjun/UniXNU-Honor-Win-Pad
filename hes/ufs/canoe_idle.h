#pragma once
#include <stdint.h>
namespace hesufs {
// Gate the low OPP strictly inside Hibern8. Never run a transfer or leave
// Hibern8 on altered clocks. Retain firmware voltage and interconnect votes.
struct CanoeIdle {
    bool sleeping=false, disabled=false;
    unsigned cycles=0;
    static constexpr unsigned high=0x503, low=0x605, mask=0x71f;
    unsigned saved[3]{};
    static unsigned rcg(unsigned i){return i==0?0x34:i==1?0x8c:0xa4;}
    template<class IO> bool uic(IO &io,bool enter){
        const unsigned status=enter?0x440:0x420;
        if(!io.held() || io.rd(0x20)!=0x400 || !(io.rd(0x30)&8) ||
           io.rd(0x24) || io.rd(0x18))return false;
        io.wr(0x20,0x400);
        if(io.rd(0x20))return false;
        io.wr(0x94,0);io.wr(0x98,0);io.wr(0x9c,0);
        io.wr(0x90,enter?0x17:0x18);
        for(unsigned n=0;n<1000;n++){
            unsigned s=io.rd(0x20);
            if(s&~status)return false;
            if(s==status){
                if(!io.held() || (io.rd(0x98)&255) || (io.rd(0x30)&0x700)!=0x100)return false;
                io.wr(0x20,status&~0x400u);
                return io.rd(0x20)==0x400;
            }
            io.delay();
        }
        return false;
    }
    template<class IO> bool change(IO &io,unsigned i,bool down){
        unsigned a=rcg(i), slow=(saved[i]&~mask)|low;
        if(!io.held() || (io.gcc(a)&1) || io.gcc(a+4)!=(down?saved[i]:slow))return false;
        unsigned target=down?slow:saved[i];
        io.putGcc(a+4,target);
        if(io.gcc(a+4)!=target)return false;
        io.putGcc(a,io.gcc(a)|1);
        for(unsigned n=0;n<200;n++){
            if(!(io.gcc(a)&1))return io.gcc(a+4)==target;
            io.delay();
        }
        return false;
    }
    template<class IO> bool enter(IO &io){
        if(disabled || sleeping)return true;
        for(unsigned i=0;i<3;i++){
            saved[i]=io.gcc(rcg(i)+4);
            if((saved[i]&0x371f)!=high || (io.gcc(rcg(i))&1)){
                disabled=true;return true;
            }
        }
        if(!uic(io,true))return false;
        sleeping=true;
        for(unsigned i=3;i;i--)if(!change(io,i-1,true))return false;
        return true;
    }
    template<class IO> bool resume(IO &io){
        if(!sleeping)return true;
        for(unsigned i=0;i<3;i++)if(!change(io,i,false))return false;
        if(!uic(io,false))return false;
        sleeping=false;++cycles;
        return true;
    }
};
}
