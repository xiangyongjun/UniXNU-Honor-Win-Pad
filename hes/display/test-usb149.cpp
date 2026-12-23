#include "usb149.h"
#include <cassert>
int main(){
 // A delayed master, delayed UTMI, stuck branches, lost ownership, invalid read.
 for(unsigned mode=0;mode<7;mode++){
    unsigned g[64]={},a[8]={},d[512]={};
    g[1]=0x0222f801;a[6]=0xfa222800;g[6]=0x88000001;g[36]=g[37]=0x08000001;
    d[72]=0x33313130;d[80]=0x4020400a;
    Usb149 u;u.power.waitForClocks=true;
    unsigned ms=0,maps=0;
    u.probe([&](unsigned pa){
        if(pa==0x139000)return g;
        if(pa==0x150000)return a;
        assert(pa==0xa60c000 && g[6]==0x08000001 && g[11]==1);
        ++maps;return d;
    },[](){},[&](unsigned delay){
        assert(delay==1);
        ++ms;
        if(ms==1){assert(g[1]==0x0222f800);g[1]=0xfa22f800;}
        if(mode==0 || mode==2){
            if(ms==4 && mode==0)g[6]=0x08000001;
            return;
        }
        g[6]=0x08000001;
        if(ms==2)g[11]=0x80000001;
        if(ms==3 && mode==4)g[6]=0;
        if(ms==3 && mode==5)g[10]=~0u;
        if(ms==3 && mode==6)g[11]=0;
        if(ms==5 && mode==1)g[11]=1;
    },[](){});
    const unsigned states[]={21,21,7,12,12,12,12};
    const unsigned waits[]={5,5,5,5,3,3,3};
    assert(u.state==states[mode] && ms==waits[mode] && maps==unsigned(mode<2));
 }
 for(unsigned m=0;m<22;m++){
    unsigned g[1024]={},a[1024]={},d[1024]={};
    g[1]=0x0222f801;a[6]=0xfa222800;g[6]=0x88000001;g[36]=g[37]=0x08000001;
    unsigned off[]={10,11,26,27,28};
    for(auto i:off)g[i]=0x8000000;
    if(m==1)g[1]=0;
    if(m==2)g[36]=1;
    if(m==3)g[26]=~0u;
    if(m==4)g[10]|=1;
    d[72]=m==5?0:m==6?0x55331000:m==7?0x33321000:0x33311000;
    d[80]=m==8?~0u:0x1122;d[451]=m==9?~0u:0x2233;
    unsigned maps=0,wait=0;
    Usb149 u;
    u.probe([&](unsigned pa)->unsigned*{
        if(pa==0x139000)return g;
        if(pa==0x150000)return m==10?nullptr:a;
        assert(pa==0xa60c000);maps++;
        return m==11?nullptr:d;
    },[&](){if(m==12&&u.id!=~0u)d[72]=0;},[&](unsigned ms){
        assert(ms==1);
        if(++wait==1){g[1]=0xfa22f800;g[6]=0x08000001;}
        else if(m>=13&&m<=17)g[off[m-13]]|=0x80000000;
        else if(m==18)g[26]=0;
        else if(m==19)g[6]=0;
    },[&](){if((m==20&&u.state==14)||(m==21&&u.state==18))g[1]=0;});
    unsigned expected[]={21,2,9,10,21,16,21,21,20,20,1,13,17,12,12,21,21,21,12,12,15,19};
    assert(u.state==expected[m]);
    if(u.state<=12)assert(!maps);
    if(u.state==21){
        assert(u.changed==(m==4?30u:31u));
        assert(u.hw==0x1122&&u.dsts==0x2233);
        for(auto i:off)assert((g[i]&0x7fffffff)==0x08000001);
    }
 }
}
