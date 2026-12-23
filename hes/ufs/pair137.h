#pragma once
#include "wired.h"
namespace hesufs {
// HES live.dtb dwc3_mem_region excludes [0,0x90000000) and [0xf0000000,2^64).
// A common numeric IOVA is legal only in distinct domains.
inline bool common137(uint64_t addr) {
    return !(addr & 4095) && addr >= 0x90000000 && addr <= 0xf0000000ULL - Aperture::length() &&
           (addr & 0x1fffff) <= 0x200000 - Aperture::length();
}
struct PairResult {
    uint32_t stage, paired, survived, clean;
};
// CPU-only: no roots are published, so freeing after an early exit needs
// no device-side invalidation. Never reuse this cleanup for attached tables.
template <class K> class Pair137 {
    struct Side {
        Wired<K> mem;
        Tables table;
        uint8_t *root = nullptr, *data[Count]{};
        uint64_t pages[32]{};
        bool allocate(uint64_t base) {
            root = mem.buildRoot(table, base);
            if (!root)
                return false;
            unsigned n = 0;
            for (unsigned j = 0; j < 4; j++)
                if (!mem.physical(root + 4096 * j, pages[n++]))
                    return false;
            for (unsigned i = 0; i < Count; i++) {
                data[i] = mem.pin(rounded(i));
                if (!data[i])
                    return false;
                for (unsigned off = 0; off < rounded(i); off += 4096)
                    if (!mem.physical(data[i] + off, pages[n++]))
                        return false;
            }
            return n == 32;
        }
        bool release() {
            for (unsigned i = Count; i; i--)
                if (data[i - 1])
                    mem.unpin(data[i - 1], rounded(i - 1));
            if (root)
                mem.unpin(root, 16384);
            return mem.empty();
        }
    } side[2];
    static constexpr uint64_t base = 0xa0000000ULL;
    void check(PairResult &r) {
        r.stage = 1;
        if (!common137(base) || !side[0].allocate(base) || !side[1].allocate(base))
            return;
        r.stage = 2;
        for (unsigned i = 0; i < 64; i++)
            for (unsigned j = 0; j < i; j++)
                if (side[i / 32].pages[i % 32] == side[j / 32].pages[j % 32])
                    return;
        r.stage = 3;
        for (auto &s : side)
            for (unsigned j = 0; j < 28; j++)
                if (!s.table.mapCoherentRW(base + j * 4096, s.pages[4 + j]))
                    return;
        r.stage = 4;
        uint64_t pa = 0;
        for (unsigned j = 0; j < 28; j++) {
            for (auto &s : side)
                if (!s.table.translateRW(base + j * 4096, pa) || pa != s.pages[4 + j])
                    return;
            ++r.paired;
        }
        auto sync = [](uint64_t, size_t) { return true; };
        r.stage = 5;
        if (!side[0].table.update(base, Aperture::length(), true, sync))
            return;
        for (unsigned j = 0; j < 28; j++) {
            auto addr = base + j * 4096;
            if (side[0].table.translateRW(addr, pa) || !side[1].table.translateRW(addr, pa) ||
                pa != side[1].pages[4 + j])
                return;
            ++r.survived;
        }
        r.stage = 6;
        if (!side[1].table.update(base, Aperture::length(), true, sync))
            return;
        for (unsigned j = 0; j < 28; j++)
            if (side[1].table.translateRW(base + j * 4096, pa))
                return;
        r.stage = 7;
    }

  public:
    PairResult run() {
        PairResult r{};
        check(r);
        bool b = side[1].release(), a = side[0].release();
        r.clean = a && b;
        if (r.clean && r.stage == 7)
            r.stage = 8;
        return r;
    }
};
} // namespace hesufs
