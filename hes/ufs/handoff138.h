#pragma once
#include "routes.h"
namespace hesufs {
// CB3 only. A clean snapshot does not confer a domain lease.
struct Bank138 {
    uint32_t stage = 0, refs = 0, smr = 0, route = 0, attr = 0, mode = 0, fsr = 0, flags = 0;
    static constexpr bool atos(uint32_t id) { return (id & (1u << 30)) && !(id & (1u << 26)); }
};
namespace detail {
template <class Gr, class Bank>
Bank138 readIdleBank(Inventory &inv, Gr gr, Bank bank) {
    Bank138 b{};
    auto valid = [&]() {
        auto r = inv.inspect(gr, false);
        return !r.errors && !r.changed && !r.usbMatches && r.ufsMatches == 1 && !r.ufsRoute &&
               r.bankZero == 1;
    };
    b.stage = 2;
    if (!valid())
        return b;
    b.stage = 3;
    for (unsigned i = 0; i < 116; i++)
        if ((inv.match[i] >> 31) && !(inv.route[i] & 0x30000) && (inv.route[i] & 255) == 3)
            ++b.refs;
    b.smr = gr(0x80c);
    b.route = gr(0xc0c);
    if (b.refs || b.smr != 0x40 || b.route != 0x20003)
        return b;
    b.stage = 4;
    uint32_t words[8]{};
    constexpr unsigned offsets[] = {0, 0x30, 0x58, 0x20, 0x24, 0x28, 0x2c, 0x100c};
    for (unsigned i = 0; i < 8; i++) {
        if (!bank(offsets[i], words[i]) || words[i] == UINT32_MAX)
            return b;
    }
    b.stage = 5;
    for (unsigned i = 0; i < 8; i++) {
        uint32_t again = 0;
        if (!bank(offsets[i], again) || again != words[i])
            return b;
    }
    if (!valid() || gr(0xc0c) != b.route)
        return b;
    b.mode = words[0];
    b.fsr = words[2];
    b.attr = words[7];
    b.flags = (b.mode & 1) | (words[1] ? 2 : 0) | ((b.fsr & ~0x600u) ? 4 : 0) |
              ((words[3] | words[4]) ? 8 : 0) | ((words[5] | words[6]) ? 16 : 0) |
              ((b.attr & 0x300ff) != 0x100ff ? 32 : 0);
    b.stage = b.flags ? 6 : 8;
    return b;
}
} // namespace detail
template <class Gr, class Bank>
Bank138 inspect138(Inventory &inv, Gr gr, Bank bank, uint32_t pre, uint32_t post,
                   uint32_t beforeMode, uint32_t afterMode) {
    Bank138 b{};
    b.stage = 1;
    if (pre != 0x80303 || post != 0x4ffff || beforeMode != 0x80010 || afterMode != 0x8ff10)
        return b;
    return detail::readIdleBank(inv,gr,bank);
}
template<class Audit,class Gr,class Bank>
Bank138 inspectReleased(Audit &audit,Gr gr,Bank bank,uint32_t release){
    if(release!=0x13908 || audit.samples!=3 || audit.failure || audit.counts!=0x202 ||
       audit.banks[0]!=5 || audit.banks[1] || audit.banks[2])return {};
    return detail::readIdleBank(audit.inv,gr,bank);
}
} // namespace hesufs
