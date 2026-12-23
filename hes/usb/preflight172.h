#pragma once
#include <stdint.h>
namespace hesusb {
// Read-only, relative to DWC3 + 0xc000. Never follow inherited bus pointers.
struct Preflight172 {
    uint32_t first[12]{};
    unsigned flags=0;
    template<class Read> void sample(Read read,bool initial,unsigned *changed=nullptr){
        constexpr unsigned offsets[]={0x700,0x704,0x708,0x70c,0x720,0x80c,0x81c,
                                      0x400,0x404,0x408,0x40c,0x110};
        uint32_t v[12];
        for(unsigned i=0;i<12;i++){
            v[i]=read(offsets[i]);
            if(v[i]==~0u)flags|=1;
            if(initial)first[i]=v[i];
            else if(first[i]!=v[i]){
                flags|=2;
                if(changed)*changed|=1u<<i;
            }
        }
        if(v[1]&0xc0000000u || !(v[3]&(1u<<22)))flags|=4;
        if(v[4])flags|=8;
        if(v[5]&0x400)flags|=16;
        if(v[6]&0x400)flags|=32;
        if(v[9] || v[10])flags|=64;
        if((v[11]&0x3000)!=0x2000)flags|=128;
        if(v[7] || v[8])flags|=256;
        if(v[2])flags|=512;
        if(v[0]&0x3f8)flags|=1024;
    }
};
}
