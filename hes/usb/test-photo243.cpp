#include "photo243.h"
#include <cassert>
struct Mock {
    unsigned mode=0,n=0;
    uint32_t *owner=nullptr;
    template<class Sync> bool read(volatile uint32_t *ch,unsigned off,unsigned &v,Sync){
        assert(off==(n%2?8u:0x46u) && ch[0]==123);
        ++n;
        if(mode==13)*owner=1;
        v=mode==4?255:mode==5 && n==4?0:mode>=6?((mode-6)>>(n%2)&1)*128:128;
        return mode!=3;
    }
};
int main(){
    using P=hesusb::Photo243;
    uint32_t p[1024]={},core[]={0x80000001,2048,2048};
    uint32_t ids[8192]{},owners[8192]{};
    p[0x808/4]=9;p[0x810/4]=1<<28;p[11]=1;
    assert(P::session(p,p)==0xb3);
    p[0x808/4]=0x109;p[0x810/4]=0x10100000;p[11]=0x80000001;
    assert(P::session(p,p)==255);
    p[11]=~0u;assert(!P::session(p,p));
    p[11]=p[0x808/4]=p[0x810/4]=0;
    p[68]=0x2000;
    assert(P::controller(p)==0x820);
    p[68]=0x3801;p[128]=0x80000040;p[176]=0x80020000;p[448]=7;
    assert(P::controller(p)==0xfff);
    p[448]=~0u;assert(!P::controller(p));
    p[68]=p[128]=p[176]=p[448]=0;
    auto sync=[](){};
    auto map=[&](unsigned pa,unsigned size)->volatile uint32_t*{
        if(pa==0xc400000)return core;
        if(pa==0xc403000){assert(size==32768);return ids;}
        if(pa==0xc43b000){assert(size==32768);return owners;}
        assert(pa==0xc4d1000 && size==4096);
        return p;
    };
    p[32]=123;
    ids[132]=ids[4096]=0x7fd; // outside bus 1
    for(unsigned i=0;i<14;i++){
        Mock m{i,0,&owners[132]};
        core[2]=i==11?0:i==12?6145:2048;
        ids[2180]=i==1?0:0x7fd;
        ids[2181]=i==2?0x7fd:0;
        owners[132]=i==10?2:0;
        unsigned expected[]={11,2,1,3,3,4,8,9,10,11,5,6,6,3};
        assert(P::repeater(m,map,sync)==expected[i]);
        if(i==1 || i==2 || (i>=10 && i<=12))assert(!m.n);
        if(i==13)assert(m.n==1);
    }
    for(unsigned i=0;i<8192;i++){
        p[0x54/4]=i&0x77;p[0x3c/4]=(i>>3)&1;p[0x50/4]=(i>>6)&2;
        p[0x64/4]=(i>>6)&12;p[0x94/4]=(i>>9)&2;p[0xb8/4]=(i>>11)&1;p[0x154/4]=i>>12;
        assert(P::phy(p,sync)==(0x4000|i));
    }
    assert(P::phy(p,[&]{p[0x54/4]^=1;})==0x2000);
    p[0x54/4]=~0u;
    assert(!P::phy(p,sync) && !P::phy(nullptr,sync));
}
