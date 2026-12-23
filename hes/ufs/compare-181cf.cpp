// Host-only differential test. Supply the patched Linux header via -I.
#include "domain.h"
#include "ylp181h-dma.h"
#include <cassert>
#include <cstdio>
using namespace hesufs;
static ylp181h_dma_state convert(Client c) {
    return {(const void *)c.provider,
            (const void *)c.active,
            (const void *)c.defaultDomain,
            c.apps,
            c.ids,
            c.sid,
            c.members,
            c.self,
            c.attached,
            c.dma,
            c.strict,
            c.fq,
            c.bound};
}
static void flags(Client &c, unsigned bits) {
    c.apps = bits & 1;
    c.attached = bits & 2;
    c.dma = bits & 4;
    c.strict = bits & 8;
    c.fq = bits & 16;
    c.bound = bits & 32;
}
int main() {
    unsigned n = 0, accepted = 0;
    for (unsigned variant = 0; variant < 20; variant++) {
        Clients c = {};
        c.ufs.provider = c.usb.provider = 1;
        c.ufs.active = c.ufs.defaultDomain = 2;
        c.usb.active = c.usb.defaultDomain = 3;
        c.ufs.sid = 0x60;
        c.usb.sid = 0x40;
        c.ufs.ids = c.ufs.members = c.ufs.self = c.usb.ids = c.usb.members = c.usb.self = 1;
        auto &a = c.ufs;
        auto &b = c.usb;
        switch (variant) {
        case 1:
            a.provider = 0;
            break;
        case 2:
            b.provider = 4;
            break;
        case 3:
            b.defaultDomain = b.active = 2;
            break;
        case 4:
            a.sid = 0x40;
            break;
        case 5:
            b.sid = 0x60;
            break;
        case 6:
            a.ids = 0;
            break;
        case 7:
            b.ids = 2;
            break;
        case 8:
            a.members = 2;
            break;
        case 9:
            b.members = 2;
            break;
        case 10:
            a.self = 0;
            break;
        case 11:
            b.self = 2;
            break;
        case 12:
            a.active = 0;
            break;
        case 13:
            b.active = 0;
            break;
        case 14:
            a.defaultDomain = 3;
            break;
        case 15:
            b.defaultDomain = 2;
            break;
        case 16:
            a.members = 0;
            break;
        case 17:
            b.members = 0;
            break;
        case 18:
            a.active = a.defaultDomain = 0;
            break;
        case 19:
            b.active = b.defaultDomain = 0;
            break;
        }
        for (unsigned i = 0; i < 4096; i++) {
            flags(a, i);
            flags(b, i >> 6);
            auto x = convert(a), y = convert(b);
            bool ok = !ylp181h_dma_reason(&x, &y);
            assert(c.ready() == ok);
            n++;
            accepted += ok;
        }
    }
    assert(accepted == 8);
    printf("181cf/HES: %u cases, %u accepted, zero mismatches\n", n, accepted);
}
