#pragma once
#include "tables.h"
namespace hesufs {
// Snapshot under the provider lock. Tokens identify live kernel objects,
// not physical addresses or values inferred from a firmware SMR.
struct Client {
    uintptr_t provider, active, defaultDomain;
    unsigned sid, ids, members, self;
    bool apps, attached, dma, strict, fq, bound;
    bool attachedToDefault(unsigned stream) const {
        return provider && apps && ids == 1 && sid == stream && members && self == 1 && attached &&
               dma && active && active == defaultDomain && strict != fq;
    }
};
struct Clients {
    Client ufs, usb;
    bool ready() const {
        return ufs.attachedToDefault(0x60) && ufs.members == 1 && ufs.strict && usb.bound &&
               usb.attachedToDefault(0x40) && usb.provider == ufs.provider &&
               usb.active != ufs.active;
    }
};
struct Grant {
    uintptr_t provider, domain;
    unsigned bank;
    uint64_t mask;
    bool coherentWalk;
};
// D132 SMMUv2, S1 40-bit input, 36-bit output, 4 KiB coherent walks.
// Context chosen by the provider. Never select an apparently idle bank by scanning.
class StrictDomain {
    Grant grant{};
    bool attempted = false, attached = false;
    uint64_t root = 0;
    static constexpr uint32_t cbar = 0x1f300, tcr = (1u << 23) | 0x3500 | (64 - 40);
    static constexpr uint32_t tcr2 = (7u << 15) | (1u << 4) | 1u;
    static constexpr uint32_t mair = 0xf404ff44, control = 0x1067;
    uint32_t observedTcr2=0;
    uint64_t tag() const { return uint64_t(grant.bank) << 48; }
    template <class P> bool registers(P &p, bool enabled = true) const {
        return p.readGr1(0x800 + 4 * grant.bank) == 1 && p.readGr1(4 * grant.bank) == cbar &&
               p.contextRead(0x10) == observedTcr2 && p.contextRead(0x30) == tcr &&
               p.readContext64(0x20) == (tag() | root) && p.readContext64(0x28) == tag() &&
               p.contextRead(0x38) == mair && p.contextRead(0x3c) == 0 &&
               (enabled ? (p.contextRead(0) & control) == control : !(p.contextRead(0) & 1));
    }

  public:
    StrictDomain() = default;
    StrictDomain(const StrictDomain &) = delete;
    unsigned asid() const { return attached ? grant.bank : ~0u; }
    template <class P> bool owns(P &p, uint64_t current) const {
        if (!attached || !current || root != current || !p.holds(grant))
            return false;
        auto c = p.clients();
        return c.ready() && c.ufs.provider == grant.provider && c.ufs.active == grant.domain &&
               p.routedTo(0x60, grant.bank) && registers(p);
    }
    template <class P> Domain acquire(P &p, const Tables &tables) {
        if (attempted)
            return {};
        attempted = true;
        root = tables.root();
        if (!tables.hesGeometry() || !root || !p.claimUnused(grant))
            return {};
        // Retain the lease on any partial failure. The owner must tear down
        // the domain before pages or the context can be reassigned.
        if (!grant.provider || !grant.domain || !grant.coherentWalk || grant.bank >= 81 ||
            !grant.mask || (grant.mask & (grant.mask + 1)) ||
            tables.window() + Aperture::length() - 1 > grant.mask || !p.holds(grant) ||
            !p.detachedAndQuiescent(grant) || (p.contextRead(0) & 1) || !p.publishTables(root))
            return {};
        p.writeGr1(0x800 + 4 * grant.bank, 1);
        p.writeGr1(4 * grant.bank, cbar);
        const uint32_t initialTcr2=p.contextRead(0x10);
        p.contextWrite(0x10, tcr2);
        p.contextWrite(0x30, tcr);
        p.writeContext64(0x20, tag() | root);
        p.writeContext64(0x28, tag());
        p.contextWrite(0x38, mair);
        p.contextWrite(0x3c, 0);
        if(!p.holds(grant) || !p.detachedAndQuiescent(grant))return {};
        observedTcr2=p.contextRead(0x10);
        if(observedTcr2!=tcr2 && !(initialTcr2==0x60 && observedTcr2==(tcr2|0x60)))return {};
        if (!p.holds(grant) || !p.detachedAndQuiescent(grant) || !registers(p, false))
            return {};
        p.contextWrite(0, control);
        if (!registers(p) || !p.bindFaultIrq(grant) || !p.attachStrict(0x60, grant))
            return {};
        attached = true;
        if (!owns(p, root)) {
            attached = false;
            return {};
        }
        return {0x60, 1, true, true, true, true, true, grant.mask};
    }
};
} // namespace hesufs
