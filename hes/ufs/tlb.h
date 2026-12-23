#pragma once
#include <stdint.h>
namespace hesufs {
// Caller holds the context lock, publishes coherent table writes before
// entry and keeps the lease until completion. Never invalidate globally.
template <class IO> bool syncAsid(IO &io, unsigned asid) {
    if (asid > 255 || !io.contextOwned(asid))
        return false;
    io.contextWrite(0x610, asid);
    io.contextWrite(0x7f0, UINT32_MAX);
    for (unsigned delay = 1; delay <= 1024; delay <<= 1) {
        for (unsigned spin = 0; spin < 10; spin++) {
            uint32_t status = io.contextRead(0x7f4);
            if (!status)
                return io.contextOwned(asid);
            if (status != 1)
                return false;
        }
        if (delay == 1024 || !io.waitUs(delay) || !io.contextOwned(asid))
            return false;
    }
    return false;
}
} // namespace hesufs
