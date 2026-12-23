#pragma once
#include "provider.h"
#include "handoff138.h"

namespace hesufs {
// Caller holds the platform registry lock throughout. Only run CPU-side
// work here: this path never publishes a root or enables a stream.
struct Usb152 {
    // Snapshot only. No combination of these bits grants an ASID.
    static constexpr uint64_t lastUsbByte=0xa0001fffULL;
    static unsigned missing(const Registry &r,volatile uint32_t *cb){
        return unsigned(!r.exclusive) | (unsigned(!r.coherent)<<1) |
               (unsigned(!r.quiescent)<<2) | (unsigned(!cb || r.freePages[3]!=cb)<<3) |
               (unsigned(r.mask<lastUsbByte)<<4) | (unsigned(!r.pageAvailable)<<5) |
               (unsigned(!r.instance || r.usb.provider!=r.instance)<<6) |
               (unsigned(r.usbQuarantined || r.owner || r.cb3Reservation ||
                         r.asid3Reservation || r.usbBank!=~0u || r.bank!=~0u)<<7);
    }
    enum Result { denied, stale, quarantined, trialFailed, complete };
    struct Handoff {
        uint32_t release, pre, post, before, after;
    };
    template<class Trial>
    static Result reserve(Registry &r, Handoff h, Trial trial) {
        auto cb = r.freePages[3], gr = r.gr0, attr = r.gr1;
        auto id = r.instance;
        auto eligible = [&]() {
            auto &u = r.usb;
            if (r.cb3Reservation || r.asid3Reservation || r.usbQuarantined || !id || r.instance != id || !r.exclusive || !r.coherent || !r.quiescent ||
                r.owner || r.bank != ~0u || r.usbRoot || !cb || !gr || !attr ||
                gr != r.gr0 || attr != r.gr1 || gr == attr || cb == gr || cb == attr ||
                ((uintptr_t(gr) | uintptr_t(attr) | uintptr_t(cb)) & 4095) ||
                u.provider != id || u.sid != 0x40 || !u.apps || u.ids != 1 ||
                u.members != 1 || u.self != 1 || u.bound || u.attached || u.active ||
                u.defaultDomain || u.dma || u.strict || u.fq || r.mask < lastUsbByte)
                return false;
            for (unsigned i=0; i<81; ++i)
                if (i != 3 && r.freePages[i] == cb) return false;
            return true;
        };
        if (h.release != 0x13908 || r.usbBank != ~0u || !eligible()) return denied;
        Inventory inv{};
        auto fence = []() {
#if defined(__aarch64__)
            __asm__ volatile("dsb sy" ::: "memory");
#else
            __atomic_thread_fence(__ATOMIC_SEQ_CST);
#endif
        };
        auto read = [&](unsigned off) { auto v=gr[off/4]; fence(); return v; };
        auto initial = inv.inspect(read,true);
        if (initial.errors || initial.usbMatches) return stale;
        uint64_t pair=0;
        auto bank = [&](unsigned off, uint32_t &v) {
            if (off==0x100c) v=attr[3];
            else if (off==0x20 || off==0x28) {
                pair=*reinterpret_cast<volatile const uint64_t*>(cb+off/4);
                v=uint32_t(pair);
            } else if (off==0x24 || off==0x2c) v=uint32_t(pair>>32);
            else if (!off || off==0x30 || off==0x58) v=cb[off/4];
            else return false;
            fence();
            return true;
        };
        auto idle = [&]() {
            auto b=inspect138(inv,read,bank,h.pre,h.post,h.before,h.after);
            return b.stage==8 && b.mode==0xe0 && b.attr==0x100ff && b.fsr==0x400;
        };
        if (!idle()) return stale;
        r.freePages[3]=nullptr;
        r.usbBank=3;
        bool ok=trial();
        if (!eligible() || r.usbBank!=3 || r.freePages[3] || !idle()) {
            r.usbQuarantined=true;
            return quarantined;
        }
        r.usbBank=~0u;
        r.freePages[3]=cb;
        return ok ? complete : trialFailed;
    }
};
} // namespace hesufs
