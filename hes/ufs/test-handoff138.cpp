#include "handoff138.h"
#include "occupancy179.h"
#include <cassert>
using namespace hesufs;
static_assert(!Bank138::atos(0x4c017e74));
static_assert(Bank138::atos(0x40000000));
int main() {
    for (unsigned test = 0; test < 14; test++) {
        uint32_t regs[1024]{};
        regs[0] = 0x002d0406;
        regs[8] = 0x4c017e74;
        regs[9] = 0x60000051;
        regs[10] = 0x5211;
        regs[512] = 0x80000060;
        regs[515] = 0x40;
        regs[771] = 0x20003;
        if (test == 2) {
            regs[516] = 0x80000041;
            regs[772] = 3;
        }
        if (test == 3)
            regs[771] = 0;
        auto gr = [&](unsigned off) {
            assert(off < 4096);
            return regs[off / 4];
        };
        Inventory inv;
        inv.inspect(gr, true);
        if (test == 4)
            regs[515] = 0x80000040;
        unsigned reads = 0;
        auto bank = [&](unsigned off, uint32_t &v) {
            ++reads;
            if (test == 5)
                return false;
            v = off == 0x100c ? 0x100ff : off == 0x58 ? 0x400 : 0;
            if (test == 6 && reads == 9)
                v = 1;
            if (test == 7 && off == 0)
                v = 1;
            if (test == 8 && off == 0x30)
                v = 1;
            if (test == 9 && off == 0x58)
                v |= 2;
            if (test == 10 && off == 0x24)
                v = 1;
            if (test == 11 && off == 0x28)
                v = 1;
            if (test == 12 && off == 0x100c)
                v = 0;
            if (test == 13 && reads == 16)
                regs[771] = 0;
            return true;
        };
        auto b = inspect138(inv, gr, bank, test == 1 ? 0 : 0x80303, 0x4ffff, 0x80010, 0x8ff10);
        if (test >= 1 && test <= 4)
            assert(!reads);
        if (test >= 7 && test <= 12)
            assert(b.flags == (1u << (test - 7)));
        unsigned stages[] = {8, 1, 3, 3, 2, 4, 5, 6, 6, 6, 6, 6, 6, 5};
        assert(b.stage == stages[test]);
        if(test==0){
            regs[514]=0x80020800;regs[770]=2;
            Occupancy179 audit{};
            reads=0;
            for(unsigned i=0;i<3;++i){
                assert(!inspectReleased(audit,gr,bank,0x13908).stage);
                assert(audit.sample(gr));
            }
            for(unsigned code=0x13900;code<=0x13909;++code)
                if(code!=0x13908)assert(!inspectReleased(audit,gr,bank,code).stage);
            audit.failure=1;assert(!inspectReleased(audit,gr,bank,0x13908).stage);
            audit.failure=0;audit.banks[0]=9;
            assert(!inspectReleased(audit,gr,bank,0x13908).stage);
            audit.banks[0]=5;
            regs[771]=3;
            assert(inspectReleased(audit,gr,bank,0x13908).stage==3);
            assert(!reads);
            regs[771]=0x20003;
            assert(inspectReleased(audit,gr,bank,0x13908).stage==8 && reads==16);
        }
    }
}
