#pragma once
#include "domain.h"
#include "routes.h"
#include "usb_pages.h"
namespace hesufs {
// Populated by the platform owner under its domain lock. A null page is
// never eligible, including firmware banks without an active SMR.
struct Registry {
    volatile uint32_t *gr0 = nullptr, *gr1 = nullptr, *freePages[81]{};
    Client ufs{}, usb{};
    // Kernel owner supplies the USB translation root and checks all four
    // table pages and mapped payloads under the same domain lock.
    uint64_t usbRoot=0;
    bool (*pageAvailable)(uintptr_t usbDomain,uint64_t pa)=nullptr;
    uintptr_t instance = 0;
    uint64_t mask = 0;
    bool coherent = false, exclusive = false, quiescent = false;
    uintptr_t owner = 0;
    unsigned bank = ~0u, usbBank = ~0u;
    bool usbQuarantined = false;
    uintptr_t cb3Reservation = 0;
    // A local reservation does not imply permission to write hardware.
    uintptr_t asid3Reservation = 0;
    UsbPages *usbPages=nullptr;
};
class Provider {
    Registry &r;
    UsbPages *const pinnedUsb;
    bool attempted = false, attached = false;
    uintptr_t usbDomain = 0;
    uint64_t peerRoot=0;
    uintptr_t token() const { return reinterpret_cast<uintptr_t>(this); }
    bool sameUsb() const {
        return pinnedUsb==r.usbPages && (!pinnedUsb || pinnedUsb->matches(r.usb.active,r.usbRoot));
    }
    bool groupValid() const {
        const Client &u = r.ufs;
        return u.provider == r.instance && u.apps && u.ids == 1 && u.sid == 0x60 &&
               u.members == 1 && u.self == 1 && !u.bound;
    }
    static void fence() {
#if defined(__aarch64__)
        __asm__ volatile("dsb sy" ::: "memory");
#else
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
#endif
    }
    uint32_t read(unsigned offset) const {
        uint32_t v = r.gr0[offset / 4];
        fence();
        return v;
    }
    bool stable() const {
        return !r.usbQuarantined && r.exclusive && r.gr0 && r.gr1 && read(0x20) == 0x4c017e74 &&
               read(0x24) == 0x60000051 && read(0x28) == 0x5211 && read(0) == 0x002d0406 &&
               !read(0x48);
    }
    // D132 inherited exact SID at slot 0. Reject another matching stream
    // or any other translation targeting the candidate bank.
    bool route(unsigned bank, bool after) const {
        if (bank == 0 || bank >= 81 || !stable())
            return false;
        unsigned expected = after ? bank : 0;
        Inventory current;
        auto status = current.inspect([&](unsigned offset) { return read(offset); }, true);
        if (!status.distinct(expected) || status.usbRoute != r.usbBank)
            return false;
        for (unsigned i = 1; i < 116; i++) {
            if (!(current.match[i] >> 31))
                continue;
            auto entry = current.route[i];
            if (!(entry & 0x30000) && (entry & 255) == bank)
                return false;
        }
        return stable() && read(0x800) == 0x80000060 && read(0xc00) == expected;
    }

  public:
    explicit Provider(Registry &registry) : r(registry), pinnedUsb(registry.usbPages) {}
    Provider(const Provider &) = delete;
    bool separatePage(uint64_t pa) const {
        return r.exclusive && r.usb.active && r.usbRoot && !(r.usbRoot&4095) &&
               r.usbRoot<(1ULL<<36) && pa && !(pa&4095) && pa<(1ULL<<36) &&
               pa!=r.usbRoot && r.pageAvailable && r.pageAvailable(r.usb.active,pa) &&
               pinnedUsb==r.usbPages && (!pinnedUsb || pinnedUsb->excludes(r.usb.active,r.usbRoot,pa));
    }
    bool holds(const Grant &g) const {
        return sameUsb() && !r.usbQuarantined && peerRoot==r.usbRoot && groupValid() && r.exclusive && r.usb.bound && r.usb.attachedToDefault(0x40) &&
               r.usb.active == usbDomain && r.usb.provider == r.instance && r.owner == token() &&
               g.domain == token() && g.provider == r.instance && g.bank == r.bank &&
               g.mask == r.mask && r.coherent;
    }
    template <class IO> bool claim(IO &io, Grant &g) {
        if (attempted)
            return false;
        attempted = true;
        if (!sameUsb() || r.cb3Reservation || r.asid3Reservation || r.usbQuarantined || !groupValid() || r.ufs.attached || r.ufs.active || r.ufs.defaultDomain ||
            !r.exclusive || !r.quiescent || !r.instance || !r.coherent || !r.mask || r.owner ||
            !r.gr0 || !r.gr1 || r.gr0 == r.gr1 || ((uintptr_t(r.gr0) | uintptr_t(r.gr1)) & 4095) ||
            !r.usb.bound || !r.usb.attachedToDefault(0x40) || r.usb.provider != r.instance ||
            r.usb.active == token())
            return false;
        for (unsigned i = 1; i < 81; i++) {
            auto page = r.freePages[i];
            if (!page || page == r.gr0 || page == r.gr1 || !route(i, false))
                continue;
            for (unsigned j = 0; j < 81; j++)
                if (i != j && r.freePages[j] == page)
                    return false;
            if (!io.bindPages(i, r.gr1, page))
                return false;
            usbDomain = r.usb.active;
            peerRoot = r.usbRoot;
            r.freePages[i] = nullptr;
            r.owner = token();
            r.bank = i;
            g = {r.instance, token(), i, r.mask, true};
            return true;
        }
        return false;
    }
    bool detachedAndQuiescent(const Grant &g) const {
        return holds(g) && !attached && r.quiescent && route(g.bank, false);
    }
    bool attach(unsigned sid, const Grant &g) {
        if (sid != 0x60 || !detachedAndQuiescent(g))
            return false;
        fence();
        r.gr0[0xc00 / 4] = g.bank;
        fence();
        attached = route(g.bank, true);
        if (attached) {
            r.ufs.active = r.ufs.defaultDomain = token();
            r.ufs.attached = r.ufs.strict = r.ufs.dma = true;
            r.ufs.fq = false;
        }
        return attached;
    }
    bool routedTo(unsigned sid, unsigned bank) const {
        return sid == 0x60 && r.owner == token() && bank == r.bank && attached && route(bank, true);
    }
    Clients clients() const {
        Clients c{};
        c.usb = r.usb;
        if (attached && r.exclusive && r.owner == token())
            c.ufs = r.ufs;
        return c;
    }
};
} // namespace hesufs
