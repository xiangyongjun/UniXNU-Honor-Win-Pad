#include <cassert>
#include <cstdint>
#include <vector>
using vm_offset_t=uintptr_t;
using vm_size_t=uintptr_t;
static uint32_t hc[1024],gr[1024],attr,mode[1024];
static unsigned maps,passes,status[2];
static bool fail,change;
extern "C" vm_offset_t ml_io_map(vm_offset_t addr,vm_size_t size){
    assert(size==4096);
    ++maps;
    switch(addr){
        case 0x1d84000:return uintptr_t(hc);
        case 0x15000000:return uintptr_t(gr);
        case 0x15001000:return uintptr_t(&attr);
        case 0x15080000:return fail?0:uintptr_t(&mode);
        default:assert(false);
    }
}
static void IOSleep(unsigned ms){
    assert(ms==2000 || ms==10000);
    if(ms==10000 && change)hc[28]+=1024;
}
static void IOLog(const char *,unsigned pass,unsigned state,...){
    assert(pass==passes+1 && pass<=2);
    status[passes++]=state;
}
#include "pre121.inc"
int main(){
    std::vector<uint32_t> pixels(panelW*panelH);
    hc[2]=0x400;hc[0]=0xd5c7031f;hc[13]=1;hc[12]=0x10f;hc[24]=1;hc[20]=0xc237f000;
    hc[28]=0xc2340000;hc[32]=1;
    gr[8]=0x4c017e74;gr[9]=0x60000051;gr[0]=0x002d0406;
    attr=1<<16;mode[0]=0xa9f00e0;
    auto run=[&](){maps=passes=0;hesUfs121(pixels.data());};
    run();assert(maps==2 && !passes);
    gr[10]=0x5211;gr[512]=0x80000060;
    auto expect=[&](unsigned n){run();assert(passes==1&&status[0]==n);};
    hc[28]=0xc2386000;hc[20]=0xc2385000;
    mode[22]=hc[8]=0x400;hc[32]=0;
    run();assert(passes==2 && status[0]==7 && status[1]==7);
    hc[32]=1;run();assert(passes==2 && status[0]==8 && status[1]==8);
    auto sample=[&](unsigned secondFsr,unsigned secondRun){
        Hes121 v={};HesUfsSample initial={};initial.lo=hc[20];
        unsigned faults=0,runs=0;
        return hesPre121(v,initial,nullptr,[&](unsigned off){
            if(off==0x80 && ++runs==2)return secondRun;
            return hc[off/4];
        },[&](){return faults++ ? secondFsr : 0x400u;});
    };
    assert(sample(0x400,1)==8);
    assert(sample(0x402,1)==2);
    assert(sample(0,1)==2);
    assert(sample(0x400,0)==6);
    mode[22]=0x402;
    run();assert(passes==2 && status[0]==2 && status[1]==2);
    mode[22]=0;hc[32]=1;
    hc[8]=0x800;expect(3);hc[8]=0;
    hc[30]=1;expect(4);hc[30]=0;
    hc[32]=2;run();assert(passes==2 && status[0]==5 && status[1]==5);hc[32]=1;
    run();assert(passes==2&&status[0]==8&&status[1]==8);
    change=true;run();assert(passes==2&&status[1]==6);
}
