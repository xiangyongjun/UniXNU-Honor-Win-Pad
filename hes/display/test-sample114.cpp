#include <cassert>
#include <cstdint>
#include <vector>
using vm_offset_t=uintptr_t;
using vm_size_t=uintptr_t;
static uint32_t hc[1024],gr[1024],attr,mode;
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
    if(ms==10000 && change)mode^=1;
}
static void IOLog(const char *,unsigned pass,unsigned state,...){
    assert(pass==passes+1 && pass<=2);
    status[passes++]=state;
}
#include "bank114.inc"
int main(){
    std::vector<uint32_t> pixels(panelW*panelH);
    hc[2]=0x400;hc[0]=0xd5c7031f;hc[13]=1;hc[12]=0x10f;hc[24]=1;hc[20]=0xc237f000;
    gr[8]=0x4c017e74;gr[9]=0x60000051;gr[0]=0x002d0406;
    attr=1<<16;mode=0xa9f00e0;
    auto run=[&](){maps=passes=0;hesUfs114(pixels.data());};
    run();assert(maps==2 && !passes);
    gr[512]=0x80000060;gr[768]=1;
    run();assert(maps==2 && passes==1 && status[0]==1);
    gr[768]=0;fail=true;
    run();assert(maps==4 && passes==1 && status[0]==2);
    fail=false;
    run();assert(maps==4 && passes==2 && status[0]==8 && status[1]==8);
    change=true;
    run();assert(maps==4 && passes==2 && status[0]==8 && status[1]==9);
}
