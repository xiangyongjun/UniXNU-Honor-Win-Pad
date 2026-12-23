#include <cassert>
#include <cstddef>
#include "../ufs/wired.h"
#include "trial189.h"
using namespace hesusb;
int main(){
    for(unsigned mode=0;mode<10;mode++){
        Trb162::Page page{};
        __builtin_memset(&page,0xaa,sizeof(page));
        unsigned regs[520]={},phase=0;
        regs[451]=0x420004;
        if(mode==1)regs[449]=0x80000000;
        if(mode==2)regs[515]=0x400;
        if(mode==3)regs[519]=~0u;
        if(mode==4)regs[258]=4096;
        if(mode==5)regs[456]=1;
        auto sync=[&](){
            if(++phase==2){
                if(mode==6)regs[519]=1;
                if(mode==7)page.ctrl=0;
                if(mode==8)page.bytes[0]=1;
            }
            if(phase==3 && mode==9)page.hi=1;
        };
        auto issue=prepare189(page,[&](unsigned i){assert(i<520);return regs[i];},sync);
        constexpr unsigned expected[]={0,4,4,6,4,4,1,16,32,64};
        assert(issue==expected[mode]);
        if(mode>0 && mode<6)assert(phase==1 && page.ctrl==0xaaaaaaaa);
        else if(mode!=9)assert(phase==3 && !page.ctrl && !page.lo && !page.bytes[0]);
    }
}
