#include "ss243.h"
#include <cassert>
#include <initializer_list>
int main(){
    using S=hesusb::Ss243;
    static_assert(S::page==0x88e9000);
    uint32_t gcc[38]{},aux[7]{},q[1024]{},pcs[1024]{},d[177]{};
    S s{gcc,aux,q,pcs};
    gcc[1]=0xfa22f800;aux[6]=0xfa222800;
    gcc[6]=gcc[36]=gcc[37]=0x08000001;
    gcc[26]=gcc[27]=1;d[72]=0x33313130;
    auto sync=[](){};
    for(unsigned i=0;i<2048;++i){
        pcs[0xe00/4]=i&1;pcs[0xe40/4]=(i>>1)&1;pcs[0xe44/4]=(i>>2)&3;
        pcs[0xe14/4]=((i>>4)&1)<<6;
        gcc[28]=((i>>5)&1)|(((i>>6)&1)<<31);
        q[0x830/4]=((i>>7)&1)<<24;
        d[176]=(((i>>8)&1)<<31)|(((i>>9)&1)<<17);
        q[0x808/4]=(i&1024)?9:0x109;
        assert(s.sample(d,sync)==(0x800|i));
    }
    for(auto p:{&gcc[28],&q[0x808/4],&q[0x830/4],&d[176]}){
        auto old=*p;*p=~0u;assert(s.sample(d,sync)==S::badControl);*p=old;
    }
    for(auto off:{0xe00,0xe14,0xe40,0xe44}){
        auto old=pcs[off/4];pcs[off/4]=~0u;
        assert(s.sample(d,sync)==S::badPcs);pcs[off/4]=old;
    }
    assert(S{}.guard()==S::mapError);
    assert(s.sample(nullptr,sync)==S::mapError);
    for(unsigned i=0;i<4;i++){
        auto bad=s;
        if(i==0)bad.aux=nullptr;
        if(i==1)bad.gcc=nullptr;
        if(i==2)bad.q=nullptr;
        if(i==3)bad.pcs=nullptr;
        assert(bad.sample(d,sync)==S::mapError);
    }
    unsigned n=0;
    assert(s.sample(d,[&]{if(++n==4)pcs[0xe14/4]^=64;})==S::changed);
    n=0;
    assert(s.sample(d,[&]{if(++n==3)aux[6]=0;})==S::power);
    aux[6]=0xfa222800;
    // A zero-length accessible region would fault if any rejected case reached PCS.
    S guarded{gcc,aux,q,pcs+1024};
    for(auto p:{&gcc[1],&aux[6],&gcc[6],&gcc[36],&gcc[37],&gcc[26],&gcc[27],&d[72]}){
        auto old=*p;*p=0;
        S::Error err=(p==&gcc[1]||p==&aux[6])?S::power:
            (p==&gcc[26]||p==&gcc[27])?S::auxClock:p==&d[72]?S::badId:S::fabric;
        assert(guarded.sample(d,sync)==err);
        *p=old;
    }
    static_assert(S::commonPage==0x88e8000);
    uint32_t common[8]{};
    assert(s.combo(d,sync)==S::mapError);
    s.common=common;
    d[0x140/4]=0x4020400a;
    for(unsigned i=0;i<2048;++i){
        d[0x14c/4]=0x100|(i&3);
        common[0]=(i>>2)&3;
        common[1]=(i>>4)&1;
        common[2]=(i>>5)&1;
        common[7]=(i>>6)&15;
        pcs[0xe00/4]=(i>>10)&1;
        assert(s.combo(d,sync)==(S::valid|i));
    }
    for(unsigned index:{0u,1u,2u,7u}){
        auto saved=common[index];
        common[index]=~0u;
        assert(s.combo(d,sync)==S::badCommon);
        common[index]=saved;
    }
    for(auto p:{&d[0x14c/4],&d[0x140/4]}){
        auto saved=*p;
        *p=0;assert(s.combo(d,sync)==S::badHardware);
        *p=~0u;assert(s.combo(d,sync)==S::badHardware);
        *p=saved;
    }
    n=0;
    assert(s.combo(d,[&]{if(++n==10)common[7]^=8;})==S::changed);
    n=0;
    assert(s.combo(d,[&]{if(++n==7)pcs[0xe00/4]^=1;})==S::changed);
    n=0;
    s.common=common+8;
    assert(s.combo(d,[&]{if(++n==8)aux[6]=0;})==S::power);
    aux[6]=0xfa222800;
    gcc[27]=0x80000001;
    assert(s.combo(d,sync)==S::auxClock);
    assert(guarded.sample(d,sync)==S::auxClock);
}
