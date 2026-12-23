#include "domain.h"
#include <cassert>
using namespace hesufs;
struct Provider {
    Clients pair = {{1, 2, 2, 0x60, 1, 1, 1, true, true, true, true, false, false},
                    {1, 3, 3, 0x40, 1, 2, 1, true, true, true, false, true, true}};
    unsigned sticky=0, fail = 0, writes = 0;
    uint32_t cb[16]{}, attrs[2]{};
    uint64_t ttbr[2]{};
    bool irq = false, routed = false;
    bool claimUnused(Grant &g) {
        g = {1, 2, fail == 2 ? 81u : 7u, 0xffffffffffULL, fail != 3};
        return fail != 1;
    }
    bool holds(const Grant &) { return fail != 4; }
    bool detachedAndQuiescent(const Grant &) { return !routed && fail != 5; }
    bool publishTables(uint64_t root) { return root == 0x400000 && fail != 6; }
    void writeGr1(unsigned off, uint32_t val) {
        assert(off == (writes == 0 ? 0x81cu : 0x1cu));
        writes++;
        attrs[off >> 11] = val;
    }
    uint32_t readGr1(unsigned off) { return attrs[off >> 11]; }
    void contextWrite(unsigned off, uint32_t val) {
        assert((off == 0x10 && writes == 2) || (off == 0x30 && writes == 3) ||
               (off == 0x38 && writes == 6) || (off == 0x3c && writes == 7) ||
               (!off && writes == 8));
        writes++;
        if (fail != 7 || off != 0x10)
            cb[off / 4] = val | (off==0x10 ? sticky : 0);
    }
    uint32_t contextRead(unsigned off) { return cb[off / 4]; }
    void writeContext64(unsigned off, uint64_t val) {
        assert((off == 0x20 && writes == 4) || (off == 0x28 && writes == 5));
        writes++;
        ttbr[(off - 0x20) / 8] = val;
    }
    uint64_t readContext64(unsigned off) { return ttbr[(off - 0x20) / 8]; }
    bool bindFaultIrq(const Grant &) {
        assert(writes == 9);
        return irq = fail != 8;
    }
    bool attachStrict(unsigned sid, const Grant &) {
        assert(irq && sid == 0x60);
        return routed = fail != 9;
    }
    Clients clients() { return pair; }
    bool routedTo(unsigned sid, unsigned bank) {
        return routed && sid == 0x60 && bank == 7 && fail != 10;
    }
};
int main() {
    alignas(4096) uint64_t mem[4][512]{};
    Tables::Page pages[4];
    for (unsigned i = 0; i < 4; i++)
        pages[i] = {mem[i], 0x400000 + i * 4096};
    Tables t;
    assert(t.build(pages, 4, 40, 36, 0x100000000ULL));
    for(unsigned mode=0;mode<3;mode++){
        Provider p;
        p.cb[4]=mode==1?0:0x60;
        p.sticky=mode==2?0x80:0x60;
        StrictDomain d;
        assert(d.acquire(p,t).ready()==(mode==0));
        if(!mode){
            assert(d.owns(p,t.root()));
            p.cb[4]=0x38011;
            assert(!d.owns(p,t.root()));
        }else assert(!p.cb[0]);
    }
    for (unsigned i = 0; i <= 16; i++) {
        Provider p;
        p.fail = i;
        if (i == 11)
            p.pair.usb.active = p.pair.usb.defaultDomain = 2;
        if (i == 12)
            p.pair.ufs.fq = true;
        if (i == 13)
            p.pair.ufs.members = 2;
        if (i == 14)
            p.pair.usb.provider = 4;
        if (i == 15)
            p.pair.usb.bound = false;
        if (i == 16)
            p.cb[0] = 1;
        StrictDomain s;
        assert(s.acquire(p, t).ready() == !i);
        if ((i && i < 7) || i == 16)
            assert(!p.writes);
        if (i == 7)
            assert(p.writes == 8 && !p.cb[0]);
        if (!i) {
            assert(s.asid() == 7 && s.owns(p, t.root()));
            assert(p.cb[4] == 0x38011 && p.cb[12] == 0x803518 && p.cb[14] == 0xf404ff44);
            assert(p.ttbr[0] == 0x7000000400000ULL && p.ttbr[1] == 0x7000000000000ULL);
            p.ttbr[0] ^= 4096;
            assert(!s.owns(p, t.root()));
            p.ttbr[0] ^= 4096;
            p.pair.usb.active = 2;
            assert(!s.owns(p, t.root()));
        } else
            assert(s.asid() == ~0u);
        assert(!s.acquire(p, t).ready());
    }
}
