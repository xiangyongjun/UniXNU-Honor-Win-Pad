#pragma once
// Host-only memory fixture. No device or file writes.
// Host test with the actual packed HES Data seed. No device I/O.
#include "volatile_data.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <vector>

struct Ops {
    bool fail = false;
    unsigned releases = 0;
    uint8_t buf[8192]{};
    void *zero(size_t n) { return fail ? nullptr : calloc(1, n); }
    uint8_t *allocate() { return static_cast<uint8_t *>(zero(4096)); }
    void release(void *p, size_t) { free(p); ++releases; }
    uint64_t copy(uint64_t at, const void *p, uint64_t n) {
        assert(at+n <= sizeof(buf));
        memcpy(buf+at,p,n);
        return n;
    }
    uint64_t read(uint64_t at, void *p, uint64_t n) {
        assert(at+n <= sizeof(buf));
        memcpy(p,buf+at,n);
        return n;
    }
};
