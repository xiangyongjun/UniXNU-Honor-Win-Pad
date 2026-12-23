#include <cstdio>
#include "usb151.h"
#include <cassert>
#include <cstdlib>
#include <cstring>
struct Mock151 {
    static inline unsigned live=0,fail=0;
    static inline size_t bytes[2]{};
    static inline uint8_t *ptr[2]{};
    static uint8_t *alloc(size_t n){
        if(n==fail)return nullptr;
        unsigned i=n<=8192;
        assert(!ptr[i]);
        ptr[i]=static_cast<uint8_t*>(std::aligned_alloc(4096,n));
        if(ptr[i]){++live;bytes[i]=n;}
        return ptr[i];
    }
    static void release(uint8_t *p,size_t n){
        unsigned i=n<=8192;
        assert(ptr[i]==p && bytes[i]==n);
        ptr[i]=nullptr;bytes[i]=0;--live;std::free(p);
    }
    static uint64_t translate(uint8_t *p){
        for(unsigned i=0;i<2;i++){
            auto delta=uintptr_t(p)-uintptr_t(ptr[i]);
            if(delta<bytes[i])return 0x100000000ull+i*0x10000+delta;
        }
        return 0;
    }
};
int main(){
 for(unsigned m=0;m<15;m++){
    unsigned g[1024]={},a[1024]={},d[1024]={},s[1024]={},attr[1024]={};
    alignas(8) unsigned cb[1024]={};
    g[1]=0x0222f801;a[6]=0xfa222800;g[6]=0x88000001;g[36]=g[37]=0x08000001;
    d[72]=0x33313130;d[80]=0x4020400a;d[451]=0x420004;d[68]=0x102004;
    s[8]=0x4c017e74;s[9]=0x60000051;s[10]=0x5211;s[0]=0x002d0406;s[512]=0x80000060;
    s[515]=0x40;s[771]=0x20003;cb[0]=0xe0;cb[22]=0x400;attr[3]=0x100ff;
    if(m==1)d[456]=1;
    if(m==2)d[259]=~0u;
    if(m==3)s[515]|=1u<<31;
    if(m==4)s[514]=0x80000044,s[770]=3;
    if(m==5)cb[8]=0x1000;
    if(m==6)d[256]=0xa0000000,d[258]=4096;
    Mock151::fail=m==7?4096:m==8?16384:0;
    unsigned delays=0;
    Usb151 u;
    u.probe<Mock151>([&](unsigned pa)->unsigned*{
        switch(pa){
        case 0x139000:return g;
        case 0x150000:return a;
        case 0xa60c000:return d;
        case 0x15000000:return s;
        case 0x15083000:assert(m!=4&&m!=11);return m==9?nullptr:cb;
        case 0x15001000:return attr;
        default:assert(false);return nullptr;
        }
    },[](){},[&](unsigned ms){
        if(ms==1){g[1]=0xfa22f800;g[6]=0x08000001;return;}
        if(++delays==2){
            if(m==10)d[259]=4;
            if(m==12)s[515]|=1u<<31;
            if(m==13)d[456]=1;
        }
    },[](){},[&](const char *arg)->unsigned{
        if(!strcmp(arg,"rel139"))return m==11?0:0x13908;
        if(!strcmp(arg,"usb135a"))return m==14?0:0x80303;
        if(!strcmp(arg,"usb135b"))return 0x4ffff;
        if(!strcmp(arg,"cb136a"))return 0x80010;
        assert(!strcmp(arg,"cb136b"));return 0x8ff10;
    });
    unsigned expected[]={0x37,0x30,0x32,0x30,0x34,0x34,0x37,0x35,0x35,0x34,0x36,0x33,0x36,0x36,0x34};
    if(u.state!=expected[m])fprintf(stderr,"mode %u stage %x bank %x event %x\n",m,u.state,u.bank.stage,u.event.step);
    assert(u.state==expected[m]&&!Mock151::live);
    if(m==6)assert(u.words[0]==0xa0000000&&u.words[2]==4096);
    if(u.state==0x37)assert(u.bank.stage==8&&u.event.step==5);
 }
}
