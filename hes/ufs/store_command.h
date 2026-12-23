#pragma once
#include "../system/store_window.h"
namespace hesstore {
// Only builds a command UPIU. No MMIO, DMA submission or device access.
struct Command {
    uint8_t bytes[32]{};
    bool build(uint64_t lba, unsigned n, bool write, bool fua=true) {
        for (auto &v:bytes) v=0;
        if (!n || n>8 || lba<first || lba>=end-reserve || n>end-reserve-lba)
            return false;
        // Same LUN and tag zero as HES block_probe.inc.
        bytes[0]=1;
        bytes[1]=write ? 0x20 : 0x40;
        bytes[14]=uint8_t(n*16);
        bytes[16]=write ? 0x2a : 0x28;
        bytes[17]=write && fua ? 8 : 0; // FUA
        for(unsigned i=0;i<4;i++) bytes[18+i]=uint8_t(lba>>(24-8*i));
        bytes[24]=uint8_t(n);
        return true;
    }
};
}
