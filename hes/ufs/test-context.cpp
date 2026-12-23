#include "context-io.h"
#include "domain.h"
#include <cassert>
using namespace hesufs;
struct TestBus : ContextIO {
    alignas(4096) uint32_t attr[1024]{}, ctx[1024]{};
    bool claimUnused(Grant &g) {
        g = {1, 2, 17, 0xffffffffffULL, true};
        return bindPages(g.bank, attr, ctx);
    }
    bool holds(const Grant &) { return true; }
    bool detachedAndQuiescent(const Grant &) { return true; }
    bool bindFaultIrq(const Grant &) { return true; }
    bool attachStrict(unsigned, const Grant &) { return true; }
    bool routedTo(unsigned, unsigned) { return true; }
    Clients clients() {
        return {{1, 2, 2, 0x60, 1, 1, 1, true, true, true, true, false, false},
                {1, 3, 3, 0x40, 1, 1, 1, true, true, true, true, false, true}};
    }
};
int main() {
    alignas(4096) uint64_t pages[4][512]{};
    Tables::Page pool[4];
    for (unsigned i = 0; i < 4; i++)
        pool[i] = {pages[i], 0x800000000ULL + i * 4096};
    Tables t;
    assert(t.build(pool, 4, 40, 36, 0x100000000ULL));
    TestBus b;
    assert(!b.bindPages(1, b.attr, b.attr) && !b.bindPages(1, b.attr, b.ctx + 1));
    StrictDomain s;
    assert(s.acquire(b, t).ready() && s.asid() == 17);
    assert(b.readContext64(0x20) == 0x11000800000000ULL);
    assert(b.attr[17] == 0x1f300 && b.attr[512 + 17] == 1);
    b.writeGr1(0, 123);
    b.contextWrite(0x58, 123);
    assert(!b.attr[0] && !b.ctx[0x58 / 4]);
    assert(!b.bindPages(0, b.attr, b.ctx));
}
