#pragma once
#include "store_command.h"

namespace hesstore {
// The backend must validate controller ownership and DMA completion before returning.
struct Completion {
    uint8_t ocs=0xff;
    uint8_t response[32]{};
    bool good() const {
        return !ocs && response[0]==0x21 && !response[1] && !response[2] &&
            !response[3] && !response[6] && !response[7] && !response[8] &&
            !response[10] && !response[11] && !response[12] && !response[13] &&
            !response[14] && !response[15];
    }
};

template<class Backend> class Transport {
    Backend &backend;
    bool submit(const Command &cmd, uint32_t count, uint8_t *dst, const uint8_t *src) {
        Completion result{};
        return backend.execute(cmd,count*4096,dst,src,result) && result.good();
    }
public:
    constexpr explicit Transport(Backend &b):backend(b){}
    bool read(uint64_t b,uint32_t n,uint8_t *p) {
        Command c;
        return p && c.build(b,n,false) && submit(c,n,p,nullptr);
    }
    bool writeFua(uint64_t b,uint32_t n,const uint8_t *p) {
        Command c;
        return p && c.build(b,n,true) && submit(c,n,nullptr,p);
    }
    bool writeCached(uint64_t b,uint32_t n,const uint8_t *p) {
        Command c;
        return p && c.build(b,n,true,false) && submit(c,n,nullptr,p);
    }
    bool sync() {
        Command c{};
        c.bytes[0]=1;
        c.bytes[16]=0x35;
        return submit(c,0,nullptr,nullptr);
    }
};
}
