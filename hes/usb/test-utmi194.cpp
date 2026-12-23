#include "utmi194.h"
#include <cassert>
using U=hesusb::Utmi194;
struct Mock {
    uint32_t reg=0x4000;
    unsigned writes=0, delays=0, fail=0;
    bool reverse=false, active=true, isolated=false;
    bool exclusiveHsPeripheral(){return active && !isolated;}
    uint32_t read(unsigned off){assert(off==0xf8808);return reg;}
    bool replace(unsigned off,uint32_t old,uint32_t next){
        constexpr unsigned expected[]={0x4100,0x4109,0x4009};
        constexpr unsigned restore[]={0x4109,0x4100,0x4000};
        assert(active && off==0xf8808 && reg==old && writes<3 && next==(reverse?restore:expected)[writes]);
        reg=next;
        ++writes;
        if(fail==writes)reg^=0x8000;
        if(fail==writes+3)active=false;
        return fail!=writes+6;
    }
    bool delayUs(unsigned low,unsigned high){
        assert(low==100 && high==1000 && writes==delays+1);
        return fail!=9+(++delays);
    }
    void quarantine(){isolated=true;}
};
int main(){
    Mock io;
    io.active=false;
    assert(U::configure(io)==U::denied && !io.writes);
    io.active=true;
    assert(U::configure(io)==U::ready && io.writes==3 && io.delays==2);
    assert(U::configure(io)==U::ready && io.writes==3);
    io.reverse=true;
    io.writes=io.delays=0;
    assert(U::restore(io,0x8000)==U::invalid && !io.writes);
    assert(U::restore(io,0x4009)==U::invalid && !io.writes);
    assert(U::restore(io,0x4000)==U::ready && io.reg==0x4000 && io.writes==3 && io.delays==2);
    assert(U::restore(io,0x4000)==U::ready && io.writes==3);
    for(unsigned i=1;i<=11;i++){
        Mock back;
        back.reverse=true;
        back.reg=0x4009;
        back.fail=i;
        assert(U::restore(back,0x4000)==U::uncertain && back.isolated);
        Mock m;
        m.fail=i;
        assert(U::configure(m)==U::uncertain && m.isolated);
        auto count=m.writes;
        assert(U::configure(m)==U::denied && count==m.writes);
    }
    constexpr unsigned invalid[]={1,8,256,265,~0u};
    for(auto value:invalid){
        Mock m;
        m.reg=value;
        assert(U::configure(m)==U::invalid && !m.writes);
    }
}
