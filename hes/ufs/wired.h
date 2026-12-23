#pragma once
#include "tables.h"
namespace hesufs {
extern "C" void *hesAlloc(size_t, size_t) __asm__("_IOMallocAligned");
extern "C" void hesFree(void *, size_t) __asm__("_IOFreeAligned");
extern "C" uintptr_t hesPhys(uintptr_t) __asm__("_ml_vtophys");
struct XnuPages {
    static uint8_t *alloc(size_t n) { return static_cast<uint8_t *>(hesAlloc(n, 4096)); }
    static void release(uint8_t *p, size_t n) { hesFree(p, n); }
    static uint64_t translate(uint8_t *p) { return hesPhys(uintptr_t(p)); }
};
// One allocation for four table pages and four separate descriptor pools.
// Quarantined objects survive failed invalidation and cannot be released here.
template <class Kernel> class Wired {
    struct Block {
        uint8_t *ptr;
        size_t size;
        bool held;
        uint64_t bus;
    };
    Block blocks[5]{};
    bool failed = false;

  public:
    Wired() = default;
    Wired(const Wired &) = delete;
    static bool valid(uint64_t pa) { return pa && !(pa & 4095) && pa < (1ULL << 36); }
    uint8_t *pin(size_t n) {
        if (failed || !n || n > rounded(Data) || (n & 4095))
            return nullptr;
        for (auto &b : blocks)
            if (!b.ptr) {
                auto p = Kernel::alloc(n);
                if (!p)
                    return nullptr;
                if (uintptr_t(p) & 4095) {
                    Kernel::release(p, n);
                    return nullptr;
                }
                __builtin_memset(p, 0, n);
                for (size_t j = 0; j < n; j += 4096) {
                    auto pa = Kernel::translate(p + j);
                    if (!valid(pa) || Kernel::translate(p + j + 4095) != pa + 4095) {
                        Kernel::release(p, n);
                        return nullptr;
                    }
                }
                b = {p, n, false, 0};
                return p;
            }
        return nullptr;
    }
    bool physical(uint8_t *p, uint64_t &pa) const {
        if (uintptr_t(p) & 4095)
            return false;
        for (auto &b : blocks)
            if (b.ptr && !b.held && uintptr_t(p) - uintptr_t(b.ptr) < b.size) {
                pa = Kernel::translate(p);
                return valid(pa);
            }
        return false;
    }
    void unpin(uint8_t *p, size_t n) {
        for (auto &b : blocks)
            if (p && b.ptr == p && !b.held && b.size == n) {
                Kernel::release(p, n);
                b = {};
                return;
            }
        failed = true;
    }
    void quarantine(Region r, size_t n) {
        failed = true;
        for (auto &b : blocks)
            if (b.ptr == r.cpu && b.size == n) {
                b.held = true;
                b.bus = r.iova;
            }
    }
    bool empty() const {
        for (auto &b : blocks)
            if (b.ptr)
                return false;
        return !failed;
    }
    uint8_t *buildRoot(Tables &t, uint64_t window) {
        auto p = pin(4 * 4096);
        if (!p)
            return nullptr;
        Tables::Page pages[4]{};
        for (unsigned i = 0; i < 4; i++) {
            auto page = p + i * 4096;
            pages[i].va = reinterpret_cast<volatile uint64_t *>(page);
            if (!physical(page, pages[i].pa)) {
                unpin(p, 16384);
                return nullptr;
            }
        }
        if (!t.build(pages, 4, 40, 36, window)) {
            unpin(p, 16384);
            return nullptr;
        }
        return p;
    }
};
} // namespace hesufs
