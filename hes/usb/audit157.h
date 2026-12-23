#pragma once
#include <stdint.h>
namespace hesusb {
// Independent audit of the unpublished 40-bit VA -> 36-bit PA, 4 KiB
// event mapping. Never follow pointers obtained from descriptors.
struct Audit157 {
    unsigned pass=0, high=0, checked=0, bad=0;
    uint64_t saved[6]{};
    template<class Mem> bool verify(Mem &mem,uint8_t *root,uint8_t *data,bool mapped,uint8_t *transfer=nullptr){
        if(bad)return false;
        if(mapped!=(pass<2)||pass>2){bad=1;return false;}
        if(pass && bool(saved[5])!=bool(transfer)){bad=2;return false;}
        uint64_t pa[6]{};
        for(unsigned i=0;i<(transfer?6u:5u);i++){
            auto ptr=i==5?transfer:i==4?data:root+i*4096;
            if(!mem.physical(ptr,pa[i]) || pa[i]<0x80000000ULL || (pa[i]&4095) ||
               pa[i]>>36 || (pass && pa[i]!=saved[i])){bad=0x10+i;return false;}
            for(unsigned j=0;j<i;j++)if(pa[i]==pa[j]){bad=0x20+i;return false;}
            if(!pass)saved[i]=pa[i];
            high|=unsigned(pa[i]>>32)<<(i*4);
        }
        // IOVA 0xa0000000 indexes 0, 2, 256, 0. The optional TRB page uses leaf 1. Each leaf
        // disappears on unmap. Validate the full descriptor, including XN.
        constexpr unsigned index[]={0,2,256,0};
        for(unsigned level=0;level<4;level++){
            auto table=reinterpret_cast<const volatile uint64_t*>(root+level*4096);
            for(unsigned n=0;n<512;n++){
                uint64_t want=0;
                if(n==index[level]){
                    if(level<3)want=pa[level+1]|3;
                    else if(mapped)want=pa[4]|0x0060000000000f47ULL;
                }
                if(level==3 && n==1 && transfer && mapped)
                    want=pa[5]|0x0060000000000f47ULL;
                if(table[n]!=want){bad=0x1000+level*512+n;return false;}
                ++checked;
            }
        }
        ++pass;
        return true;
    }
};
}
