#include "usb150.h"
#include <cassert>
int main(){
 for(unsigned m=0;m<16;m++){
    unsigned g[1024]={},a[1024]={},d[1024]={},s[1024]={};
    g[1]=0x0222f801;a[6]=0xfa222800;g[6]=0x88000001;g[36]=g[37]=0x08000001;
    d[72]=0x33313130;d[80]=0x4020400a;d[451]=0x420004;d[68]=0x2000;
    s[8]=0x4c017e74;s[9]=0x60000051;s[10]=0x5211;s[0]=0x002d0406;s[512]=0x80000060;
    if(m==1)d[72]=0;
    if(m==2)d[80]=0;
    if(m==4)s[18]=1;
    if(m==6)d[128]=~0u;
    if(m==10||m==11){s[513]=0x80000040;s[769]=m==10?3:0;}
    if(m==12){d[68]=0x1800;d[449]=0xc0000000;d[456]=3;d[451]=0;}
    Usb150 u;
    u.probe([&](unsigned pa)->unsigned*{
        switch(pa){
        case 0x139000:return g;
        case 0x150000:return a;
        case 0xa60c000:return d;
        case 0x15000000:return m==3?nullptr:s;
        default:assert(false);return nullptr;
        }
    },[](){},[&](unsigned ms){
        if(ms==1){g[1]=0xfa22f800;g[6]=0x08000001;return;}
        if(m==7)g[6]=0;
        if(m==8)d[449]=1;
        if(m==9)s[513]=0x80000040;
        if(m==13)d[451]^=1u<<22;
        if(m==14)d[451]^=0x100;
        if(m==15)d[176]=2;
    },[&](){if(m==5&&u.state==0x23)g[1]=0;});
    unsigned expected[]={0x28,16,0x20,0x21,0x22,0x23,0x24,0x25,0x26,0x27,0x28,0x28,0x28,0x26,0x28,0x26};
    assert(u.state==expected[m]);
    if(m==0)assert(u.flags==0x22&&u.route==~0u);
    if(m==10)assert(u.flags==0x100a2&&u.route==3);
    if(m==11)assert(u.flags==0x10022&&u.route==0);
    if(m==12)assert(u.flags==0x5d);
 }
}
