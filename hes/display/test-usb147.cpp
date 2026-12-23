#include "usb147.h"
#include <cassert>
int main(){
    for(unsigned m=0;m<22;m++){
        uint32_t g[1024]={},p[1024]={},d[1024]={};
        unsigned off[]={0x90,0x94,0x18,0x28,0x2c,0x68,0x6c,0x70};
        for(auto v:off)g[v/4]=1;
        g[1]=p[6]=0x80000000;
        d[0x120/4]=m==20?0x33310000:m==21?0x33320000:0x55330000;
        if(m==2)g[1]=0;
        if(m==5)d[0x120/4]=~0u;
        if(m==7)d[0x70c/4]=~0u;
        if(m>=8&&m<16)g[off[m-8]/4]=0x80000001;
        if(m==16)p[6]=0;
        if(m==17)g[1]=~0u;
        if(m==18)g[6]=0;
        unsigned n=0,maps=0;
        Usb147 u;
        u.probe([&](unsigned pa)->const uint32_t*{
            if(pa==0x139000)return m==1?nullptr:g;
            if(pa==0x150000)return p;
            assert(pa==0xa60c000);maps++;
            if(m==4)g[6]=0;
            return m==3?nullptr:d;
        },[&](){if(++n==3&&m==6)d[0x120/4]++;});
        unsigned expected=m==0||m>=19?8:m>=8?2:m;
        assert(u.state==expected);
        if(expected<=2)assert(!maps);
        if(m>=8&&m<16)assert(u.missing==(4u<<(m-8)));
        if(expected<5)assert(u.id==~0u);
    }
}
