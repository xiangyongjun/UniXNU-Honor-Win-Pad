#include "platform.h"
#include <cassert>
using namespace hesufs;
static bool irqOK;
static unsigned line;
static void (*handler)(void *);
static void *cookie;
extern "C" int armcpu_spi_claim(uint32_t,void *,bool){__builtin_trap();}
extern "C" int armcpu_spi_attach(uint32_t id, bool edge, void (*fn)(void *), void *arg,
                                 uint32_t *readback, uint64_t *) {
    assert(!edge);
    line = id;
    handler = fn;
    cookie = arg;
    *readback = 3;
    return irqOK ? 0 : -1;
}
int main() {
    for (unsigned fault = 0; fault <= 27; fault++) {
        alignas(4096) uint32_t gr0[1024]{}, gr1[1024]{}, cb[1024]{}, hci[1024]{};
        alignas(4096) uint64_t pages[4][512]{};
        Tables t;
        Tables::Page pool[4];
        for (unsigned i = 0; i < 4; i++)
            pool[i] = {pages[i], 0x400000 + i * 4096};
        assert(t.build(pool, 4, 40, 36, 0x100000000ULL));
        Registry r{};
        r.gr0 = gr0;
        r.gr1 = gr1;
        r.freePages[34] = cb;
        r.ufs = {1, 0, 0, 0x60, 1, 1, 1, true, false, false, false, false, false};
        r.usb = {1, 3, 3, 0x40, 1, 1, 1, true, true, true, true, false, true};
        r.usbRoot = 0x900000;
        r.pageAvailable = [](uintptr_t id, uint64_t pa) { return id == 3 && pa != 0x901000; };
        r.usbBank = 5;
        r.instance = 1;
        r.mask = 0xffffffffffULL;
        r.coherent = r.exclusive = r.quiescent = true;
        gr0[0] = 0x002d0406;
        gr0[8] = 0x4c017e74;
        gr0[9] = 0x60000051;
        gr0[10] = 0x5211;
        gr0[512] = 0x80000060;
        gr0[513] = 0x80000040;
        gr0[769] = 5;
        cb[0x58 / 4] = 0x400;
        line = 0;
        irqOK = true;
        switch (fault) {
        case 1:
            r.exclusive = false;
            break;
        case 2:
            r.quiescent = false;
            break;
        case 3:
            r.usb.attached = false;
            break;
        case 4:
            gr0[769] = 34;
            break;
        case 5:
            gr0[514] = 0x80200040;
            break;
        case 6:
            cb[0] = 1;
            break;
        case 7:
            irqOK = false;
            break;
        case 8:
            r.freePages[34] = nullptr;
            break;
        case 9:
            gr0[10] = 0;
            break;
        case 10:
            r.freePages[2] = cb;
            break;
        case 11:
            cb[0x58 / 4] = 0x402;
            break;
        case 12:
            r.owner = 2;
            break;
        case 14:
            r.ufs.members = 2;
            break;
        case 16:
            r.usbBank = 4;
            break;
        case 17:
            gr0[513] = 0;
            break;
        case 18:
            gr0[769] = 0;
            break;
        case 20:
            r.usbRoot = t.root();
            break;
        case 21:
            r.pageAvailable = nullptr;
            break;
        case 22:
            r.pageAvailable = [](uintptr_t, uint64_t pa) { return pa != 0x403000; };
            break;
        case 23:
            cb[0x20 / 4] = 0x1000;
            break;
        case 24:
            cb[0x2c / 4] = 0x80;
            break;
        case 27:
            r.cb3Reservation = 1;
            break;
        case 26:
            r.usbQuarantined = true;
            break;
        case 25:
            cb[0x30 / 4] = 0x18;
            break;
        case 19:
            gr0[514] = 0x80000040;
            break;
        case 15:
            r.ufs.active = 4;
            break;
        case 13:
            gr0[512] = 0x80000061;
            break;
        }
        Platform p(hci, t, r);
        const auto initialOwner=r.owner;
        assert(!p.acquireDomain().ready() && r.owner==initialOwner && !line && !gr0[768]);
        ControllerRecord owner{uintptr_t(hci),uintptr_t(&p),9,true,true,true,0,0,0,0,0};
        assert(p.bindController(&owner,[](void *arg,ControllerRecord &r){
            r=*static_cast<ControllerRecord *>(arg);return true;
        },9));
        owner.callbacks=1;
        assert(!p.acquireDomain().ready() && r.owner==initialOwner && !line && !gr0[768]);
        owner.callbacks=0;
        auto d = p.acquireDomain();
        assert(d.ready() == !fault);
        if (fault >= 23 || fault == 11)
            assert(!gr1[34] && !cb[0] && !line);
        assert(gr0[768] == (fault ? 0 : 34));
        assert(gr0[769] == (fault == 4 ? 34 : fault == 18 ? 0 : 5));
        if (!fault) {
            assert(line == 347 && p.active(d) && p.leaseWindow(d, Aperture::length()));
            assert(p.exclusive() && p.noOutstanding());
            assert(!p.mapCoherentRW(t.window(), 0x901000));
            r.usbQuarantined = true;
            assert(!p.active(d));
            r.usbQuarantined = false;
            r.usbRoot += 4096;
            assert(!p.active(d));
            r.usbRoot -= 4096;
            r.usb.active = r.usb.defaultDomain = 4;
            assert(!p.active(d));
            r.usb.active = r.usb.defaultDomain = 3;
            assert(p.active(d));
            cb[0x58 / 4] = 0x402;
            handler(cookie);
            cb[0x58 / 4] = 0x400;
            assert(!p.active(d));
        }
    }
}
