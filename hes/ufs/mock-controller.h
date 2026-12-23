#pragma once
#include "controller.h"
#include <cassert>
using namespace hesufs;
struct Bus {
    unsigned regs[193] = {}, writes = 0, fault = 0;
    Bus() {
        regs[2] = 0x400;
        regs[0] = 0xd5c7031f;
        regs[12] = 0x10f;
        regs[13] = regs[24] = 1;
        regs[8] = 0x400;
        regs[20] = 0xc2385000;
        regs[28] = 0xc2386000;
    }
    bool exclusive() { return fault != 1; }
    bool noOutstanding() { return fault != 2; }
    unsigned read(unsigned off) { return regs[off / 4]; }
    void write(unsigned off, unsigned value) {
        const unsigned sequence[] = {0x60, 0x34, 0x50, 0x54, 0x70, 0x74, 0x80, 0x60};
        assert(writes < 8 && sequence[writes] == off);
        ++writes;
        if (fault != writes + 10)
            regs[off / 4] = value;
    }
    bool waitClear(unsigned off, unsigned mask, unsigned us) {
        assert(us == 1000);
        return !(read(off) & mask);
    }
    bool validMappings(const Memory &) { return fault != 3; }
    bool linkAndPrivateIrqReady() { return fault != 4; }
    bool configureInterrupts() { return fault != 5; }
};
