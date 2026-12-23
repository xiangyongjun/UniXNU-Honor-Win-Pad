#pragma once
#include <stdint.h>
namespace hesusb {
// Detached USB domain only. Caller retains pages on false. The platform
// must own the ASID and context under its lock throughout. No global flush.
template<class IO> bool invalidate172(IO &io,unsigned asid){
    if(!asid || asid>255)return false;
    auto held=[&](){return io.ownsDetached(3,0x40,asid);};
    if(!held() || io.contextRead(0x7f4)!=0)return false;
    io.publishFence();
    for(unsigned i=0;i<2;i++){
        uint64_t va=(uint64_t(asid)<<48)|((0xa0000000ULL+4096*i)>>12);
        if(!held() || !io.write64Checked(0x600,va))return false;
    }
    if(!held() || !io.write32Checked(0x7f0,UINT32_MAX))return false;
    for(unsigned delay=1;delay<=1024;delay*=2){
        for(unsigned i=0;i<10;i++){
            if(!held())return false;
            auto v=io.contextRead(0x7f4);
            if(!v)return held() && !io.contextRead(0x7f4) && held();
            if(v!=1)return false;
        }
        if(delay==1024 || !io.waitUs(delay))return false;
    }
    return false;
}
}
