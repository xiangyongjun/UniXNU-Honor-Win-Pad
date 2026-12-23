#include "mock-controller.h"
struct Drift : Bus {
    unsigned target=0, occurrence=0, reads=0;
    unsigned read(unsigned off) {
        if(off==target && ++reads==occurrence)regs[off/4]^=1;
        return Bus::read(off);
    }
};
int main() {
    constexpr unsigned offsets[]={0x50,0x54,0x70,0x74};
    for(unsigned off:offsets)for(unsigned n=2;n<=5;n++){
        Drift b;
        b.target=off;b.occurrence=n;
        Controller<Drift> c(b);
        assert(!(c.stopTransfer() && c.stopHce()));
        assert(b.writes==unsigned(n>=4));
    }
    for(unsigned i=0;i<6;i++){
        Bus b;
        if(i==0)b.regs[20]=0;
        if(i==1)b.regs[28]=0;
        if(i==2)b.regs[28]=b.regs[20];
        if(i==3)b.regs[21]=16;
        if(i==4)b.regs[29]=16;
        if(i==5)b.regs[28]+=512;
        Controller<Bus> c(b);
        assert(!c.stopTransfer() && !b.writes);
    }
    Memory m = {};
    m.pool[Transfer].iova = 0x100001000ULL;
    m.pool[Task].iova = 0x200002000ULL;
    for (unsigned i = 0; i <= 18; i++) {
        Bus b;
        b.fault = i;
        Controller<Bus> c(b);
        bool ok = c.stopTransfer();
        if (i == 6)
            b.regs[0x78 / 4] = 1;
        ok = ok && c.stopHce();
        if (ok) {
            b.regs[13] = 1; // simulate successful platform reset, HCE and link
            if (i == 7)
                b.regs[12] = 0x11f;
            ok = c.publishStopped(m);
            if (i == 8)
                b.regs[0x54 / 4] = 0;
            if (i == 9)
                b.regs[0x58 / 4] = 1;
            if (i == 10)
                b.regs[0x300 / 4] = 1;
            ok = ok && c.startAndVerifyBoth(m);
        }
        assert(ok == (i == 0));
        unsigned n = b.writes;
        if (!i)
            assert(n == 8);
        if (i == 6)
            assert(n == 1);
        if (i == 17)
            assert(n == 7);
        assert(!c.stopTransfer() && !c.startAndVerifyBoth(m) && n == b.writes);
    }
}
