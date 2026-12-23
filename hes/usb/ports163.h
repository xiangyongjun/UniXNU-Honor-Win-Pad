#pragma once
#include "command163.h"
namespace hesusb {
// Base is DWC3 + 0xc000. The platform holds its exclusive lock throughout
// the session, verifies both mappings and supplies a device memory barrier.
struct Ports163 {
    volatile uint32_t *base;
    Trb162::Page &transfer;
    const Report154 &report;
    uint16_t vid,pid;
    void *context;
    bool (*leased)(void *,volatile uint32_t *,Trb162::Page *);
    void (*sync)();
    void (*waitOneUs)();
    bool ready(unsigned d)const{
        return d<2 && base && !(uintptr_t(base)&4095) &&
            uintptr_t(base)!=uintptr_t(&transfer) && vid && vid!=65535 &&
            sync && waitOneUs && leased && leased(context,base,&transfer);
    }
    bool readCmd(unsigned d,uint32_t &out){
        if(!ready(d))return false;
        sync();out=base[0x203+4*d];sync();return true;
    }
    bool writeParam(unsigned d,unsigned i,uint32_t v){
        if(i>2 || v!=(i==1?Trb162::bus:0) || !ready(d))return false;
        sync();base[0x202+4*d-i]=v;sync();return true;
    }
    bool writeCmd(unsigned d,uint32_t cmd){
        if(cmd!=0x406 || !ready(d))return false;
        sync();base[0x203+4*d]=cmd;sync();return true;
    }
};
}
