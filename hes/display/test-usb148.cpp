#include "usb148.h"
#include <cassert>
int main(){
 for(unsigned mode=0;mode<4;++mode){
    unsigned g[64]={},a[8]={};
    g[1]=0x0222f801;a[6]=0xfa222800;g[6]=0x88000001;g[36]=g[37]=1;
    if(mode==2)g[6]=~0u;
    else if(mode==3){g[36]=0;g[37]=0;}
    else a[6]=0;
    unsigned waits=0;
    Usb148 u;u.waitForClocks=true;u.jointStartup=true;
    u.probe([&](unsigned pa){return pa==0x139000?g:a;},[](){},[&](unsigned ms){
        if(ms==10){
            assert(g[1]==0x0222f801 && !u.polls);
            if(++waits==100 && !mode)a[6]=0xfa222800;
        }else{
            assert(!mode && ms==1 && g[1]==0x0222f800);
            g[1]=0xfa22f800;g[6]=0x08000001;
        }
    });
    assert(waits==(mode==2?0u:100u));
    assert(u.state==(mode?2u:8u) && u.polls==unsigned(!mode));
    const unsigned masks[]={0,2,4,24};
    assert(u.mismatch==masks[mode]);
    if(mode)assert(g[1]==0x0222f801);
 }
 for(unsigned mode=0;mode<4;++mode){
    unsigned g[64]={},a[8]={};
    g[1]=0x0222f801;a[6]=0xfa222800;g[6]=0x88000001;g[36]=1;g[37]=mode==2?1:0;
    unsigned waits=0,polls=0,maps=0;
    Usb148 u;u.waitForClocks=true;
    u.probe([&](unsigned pa){++maps;return pa==0x139000?g:a;},
        [&](){if(mode==2 && !waits)g[37]=3;},[&](unsigned ms){
            if(ms==10){
                assert(!polls && g[1]==0x0222f801);
                if(++waits==2 && mode!=1)g[37]=1;
            }else{
                assert(ms==1);++polls;
                if(mode!=3){g[1]=0x8222f800;g[6]=1;}
            }
        });
    assert(maps==2);
    assert(waits==(mode==2?1u:mode==1?3u:2u));
    assert(polls==(mode==3?20u:mode==1?0u:1u));
    assert(u.state==(mode==1?2u:mode==3?4u:8u));
 }
 for(unsigned m=0;m<13;m++){
    unsigned g[1024]={},a[1024]={};
    g[1]=0x0222f801;a[6]=0xfa222800;g[6]=0x88000001;g[36]=g[37]=1;
    if(m==2)g[1]^=2;
    if(m==9)a[6]=0;
    if(m==10)g[36]=0;
    if(m==11)g[37]=0;
    if(m==12)g[6]=1;
    unsigned ticks=0,n=0,old=g[1];
    Usb148 u;
    u.probe([&](unsigned pa)->unsigned*{
        assert(pa==0x139000||pa==0x150000);
        return m==1?nullptr:pa==0x139000?g:a;
    },[&](){
        ++n;
        if(m==3&&n==1)g[37]=3;
        if(m==6&&n==3)g[1]&=0x7fffffff;
    },[&](unsigned ms){
        assert(ms==1&&g[1]==0x0222f800);
        ++ticks;
        if(m==5)g[1]=~0u;
        if(m!=4&&ticks==3)g[1]|=0x80000000;
        if(m==8)g[6]=1;
    });
    assert(u.state==(m==0?7:m>=9?2:m));
    if(u.state<=3)assert(!ticks&&g[1]==old);
    if(m==4)assert(ticks==20);
    if(m==8)assert(u.polls==3&&u.after==0x8222f800);
 }
}
