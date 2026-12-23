#include "routes.h"
#include <cassert>
#include <initializer_list>
using namespace hesufs;
int main() {
    uint32_t regs[1024] = {};
    regs[0] = 0x002d0406;
    regs[8] = 0x4c017e74;
    regs[9] = 0x60000051;
    regs[10] = 0x5211;
    regs[512] = 0x80000060;
    Inventory inv;
    auto read = [&](unsigned off) {
        assert(off <= 0xdcc);
        return regs[off / 4];
    };
    auto s = inv.inspect(read, true);
    assert(!s.errors && !s.usbMatches && !s.distinct(0));
    regs[627] = 0x80000040;
    regs[883] = 5;
    assert(inv.inspect(read, false).changed == 1);
    s = inv.inspect(read, true);
    assert(s.distinct(0) && s.bankZero == 1 && s.valid == 2);
    unsigned full=0, fast=0;
    assert(inv.inspect([&](unsigned off){++full;return read(off);},false).distinct(0));
    assert(inv.comparePinned([&](unsigned off){++fast;return read(off);}).distinct(0));
    assert(full==246 && fast==132);
    regs[513]=0x80000042;
    regs[769]=7;
    assert(inv.inspect(read,true).distinct(0));
    full=fast=0;
    assert(inv.inspect([&](unsigned off){++full;return read(off);},false).distinct(0));
    assert(inv.comparePinned([&](unsigned off){++fast;return read(off);}).distinct(0));
    assert(full==248 && fast==135);
    regs[513]=regs[769]=0;
    assert(inv.inspect(read,true).distinct(0));
    for(unsigned i=0;i<116;i++){
        uint32_t &smr=regs[512+i];
        smr^=0x80000000;
        assert(!inv.comparePinned(read).distinct(0));
        smr^=0x80000000;
        assert(inv.comparePinned(read).distinct(0));
    }
    for(unsigned addr:{0x800u,0xc00u,0x9ccu,0xdccu,0x48u}){
        unsigned seen=0;
        auto changed=inv.comparePinned([&](unsigned off){
            return read(off)^unsigned(off==addr && ++seen==2);
        });
        assert(seen==2 && !changed.distinct(0));
    }
    regs[883] = 0;
    assert(!inv.inspect(read, true).distinct(0));
    regs[883] = 5;
    regs[513] = 0x80200040;
    s = inv.inspect(read, true);
    assert(s.usbMatches == 2 && s.ufsMatches == 2 && s.errors == 16);
    regs[513] = 0;
    regs[883] = 0x10000;
    assert(!inv.inspect(read, true).distinct(0));
    regs[883] = 81;
    assert(inv.inspect(read, true).errors == 8);
    regs[883] = 5;
    unsigned n = 0;
    s = inv.inspect(
        [&](unsigned off) {
            if (off == 0xdcc && ++n == 2)
                return 6u;
            return read(off);
        },
        true);
    assert(s.errors == 4);
    regs[18] = 1;
    assert(inv.inspect(read, true).errors == 1);
}
