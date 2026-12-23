#include "tlb.h"
#include <cassert>
struct Fake {
    unsigned writes = 0, reads = 0, busy = 0, elapsed = 0;
    bool owned = true, lost = false;
    bool contextOwned(unsigned asid) { return owned && asid == 3 && !(lost && reads); }
    void contextWrite(unsigned offset, uint32_t value) {
        if (!writes)
            assert(offset == 0x610 && value == 3);
        else
            assert(writes == 1 && offset == 0x7f0 && value == UINT32_MAX);
        writes++;
    }
    uint32_t contextRead(unsigned offset) {
        assert(offset == 0x7f4 && writes == 2);
        if (busy == UINT32_MAX)
            return UINT32_MAX;
        return reads++ < busy;
    }
    bool waitUs(unsigned n) {
        elapsed += n;
        return true;
    }
};
int main() {
    Fake f;
    assert(!hesufs::syncAsid(f, 256) && !hesufs::syncAsid(f, 2) && !f.writes);
    f.busy = 25;
    assert(hesufs::syncAsid(f, 3) && f.elapsed == 3);
    f = {};
    f.lost = true;
    assert(!hesufs::syncAsid(f, 3));
    f = {};
    f.busy = 1000;
    assert(!hesufs::syncAsid(f, 3) && f.elapsed == 1023 && f.reads == 110);
    f = {};
    f.busy = UINT32_MAX;
    assert(!hesufs::syncAsid(f, 3) && !f.elapsed);
}
