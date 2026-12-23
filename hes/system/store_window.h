#pragma once
#include <stdint.h>
#include "../../upstream/drivers/RamBlock/PersistOverlay.h"

namespace hesstore {
// Geometry specific to the HES-W00 unixnu partition and 16 GiB seed.
// The caller must verify live GPT and SHNGROOT pins before using any device.
constexpr uint64_t begin = 57510400, end = 124619264, reserve = 262144;
constexpr uint64_t pages = 4194304;
constexpr uint64_t blocks = pages + (pages + 32767)/32768 + 1;
constexpr uint64_t first = end - reserve - blocks;
static_assert(first >= begin + 17603493888ULL/4096 + 1024, "root guard");

template<class Medium> class Window {
    Medium &medium;
    bool writable, failed = false;
    bool transfer(uint64_t rel, uint32_t n, uint8_t *dst, const uint8_t *src, bool cached=false) {
        if (failed || !n || rel >= blocks || n > blocks-rel || (src && !writable)) return false;
        while (n) {
            const uint32_t step = n > 8 ? 8 : n;
            bool ok;
            if (!src) ok=medium.read(first+rel,step,dst);
            else if (cached) ok=medium.writeCached(first+rel,step,src);
            else ok=medium.writeFua(first+rel,step,src);
            if (!ok) {
                failed = true;
                return false;
            }
            if (src) src += step*4096;
            else dst += step*4096;
            rel += step;
            n -= step;
        }
        return true;
    }
public:
    constexpr explicit Window(Medium &m, bool rw=false):medium(m),writable(rw) {}
    bool read(uint64_t b,uint32_t n,void *p) {
        return p && transfer(b,n,static_cast<uint8_t *>(p),nullptr);
    }
    bool write(uint64_t b,uint32_t n,const void *p) {
        return p && transfer(b,n,nullptr,static_cast<const uint8_t *>(p));
    }
    // IcelandSourceStorage semantics: only sync confirms durable cached writes.
    bool writeCached(uint64_t b,uint32_t n,const void *p) {
        return p && transfer(b,n,nullptr,static_cast<const uint8_t *>(p),true);
    }
    bool sync() {
        if (failed || !writable) return false;
        if (!medium.sync()) failed=true;
        return !failed;
    }
};
}
