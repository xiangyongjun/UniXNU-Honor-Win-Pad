#include "mapping.h"
#include "mock-mapping.h"
#include "tables.h"
struct RealTables : Ops {
    Tables t;
    alignas(4096) uint64_t words[3][512]{};
    unsigned calls = 0, drop = 0;
    RealTables() {
        Tables::Page p[] = {{words[0], 0x100000}, {words[1], 0x200000}, {words[2], 0x300000}};
        assert(t.build(p, 3, 36, 40, 0x100000000ULL));
    }
    bool active(const Domain &) { return t.root() == 0x100000; }
    bool mapCoherentRW(uint64_t a, uint64_t p) { return t.mapCoherentRW(a, p); }
    bool translateRW(uint64_t a, uint64_t &p) { return t.translateRW(a, p); }
    bool publishCoherent(const Memory &) { return calls == 4; }
    bool update(uint64_t a, size_t n, bool remove) {
        return t.update(a, n, remove, [&](uint64_t, size_t) { return ++calls != drop; });
    }
    bool commit(uint64_t a, size_t n) { return update(a, n, false); }
    bool unmapAndDrain(uint64_t a, size_t n) { return update(a, n, true); }
};
int main() {
    Domain d = {0x60, 1, true, true, true, true, true, 0xfffffffff};
    for (unsigned i = 0; i <= 8; i++) {
        RealTables ops;
        ops.drop = i;
        Mapping<RealTables> m{ops};
        Memory memory{};
        bool ok = prepare(m, memory, d);
        assert(ok == (!i || i > 4));
        if (ok) {
            assert(get32(memory.pool[Transfer].cpu + 20) == 1);
            for (unsigned k = Count; k; k--)
                m.release(memory.pool[k - 1], rounded(k - 1));
        }
        if (i)
            assert(!ops.t.root() && ops.held && ops.pages);
        else
            assert(ops.calls == 8 && !ops.pages && !ops.held);
    }
}
