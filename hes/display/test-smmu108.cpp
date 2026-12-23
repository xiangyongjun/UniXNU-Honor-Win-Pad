#include "card.h"
#include "ufs107.h"
#include "smmu108.h"
#include <cassert>
#include <vector>
int main(){
    uint32_t regs[1024]={};
    HesRoute s={};
    unsigned unstable=0;
    auto run=[&](){
        unsigned seen=0;
        return hesRoute(s,[&](unsigned off){
            assert(!(off&3) && off<4096);
            assert(off==0 || off==0x20 || off==0x24 || off==0x48 ||
                   (off>=0x800 && off<0x800+4*(regs[8]&255)) ||
                   (off>=0xc00 && off<0xc00+4*(regs[8]&255)));
            if(unstable && off==unstable && seen++)return 0xffffffffU;
            return regs[off/4];
        });
    };
    assert(run()==1);
    // D108 photo. The table was not recorded, so synthesize a nonmatching
    // valid slot at the end of the observed 116-slot bank.
    regs[8]=0x4c017e74;regs[9]=0x60000051;regs[0]=0x002d0406;
    regs[512+115]=0x80000061;
    assert(run()==4 && !s.matches && s.slot==0xffffffff && !s.smr && !s.s2cr);
    regs[512+115]=0x80000060;
    assert(run()==8 && s.matches==1 && s.slot==115);
    auto usb=[&](){return hesRoute(s,[&](unsigned off){return regs[off/4];},0x40);};
    regs[515]=0x40;regs[771]=0x20003;
    assert(usb()==4 && !s.matches);
    regs[515]=0x80000040;
    assert(usb()==7 && s.slot==3);
    regs[771]=3;
    assert(usb()==8 && s.s2cr==3);
    assert(run()==8 && s.slot==115);
    regs[515]=regs[771]=0;
    regs[512+115]=0;
    regs[8]=(1U<<27)|(12<<9)|255;
    regs[9]=64;
    regs[0]=1;assert(run()==2);
    regs[0]=0;regs[18]=1;assert(run()==2);
    regs[18]=0;assert(run()==5);
    regs[0]=0x400;assert(run()==4);
    const unsigned m=512+254,r=768+254;
    regs[m]=0x80000060;
    regs[r]=0x10000;
    assert(run()==9 && s.matches==1 && s.slot==254);
    regs[r]=0x20000;assert(run()==7);
    regs[r]=0x30000;assert(run()==3);
    regs[r]=64;assert(run()==3);
    regs[r]=63;assert(run()==8);
    regs[512]=0x80010061;assert(run()==6 && s.matches==2);
    regs[512]=0x80000061;assert(run()==8);
    unstable=0xc00+4*254;assert(run()==3);unstable=0;
    regs[0]=8;assert(run()==1);
    regs[8]|=256;regs[m]=0x60;assert(run()==5);
    regs[r]=1024|3;assert(run()==8);
    regs[r]=1024|0x10000;assert(run()==9);
    std::vector<uint32_t> pixels(panelW*panelH,0x12345678);
    hesRoutePanel(pixels.data(),1,9,s);
    hesRoutePanel(pixels.data(),2,3,s);
    assert(pixels[339*panelW]==0x12345678 && pixels[1760*panelW]==0x12345678);
    assert(pixels[360*panelW+85]==0xff50efbc && pixels[1080*panelW+85]==0xffffbd4a);
}
