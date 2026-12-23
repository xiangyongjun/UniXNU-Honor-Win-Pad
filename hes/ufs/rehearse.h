#pragma once
#include "mapping.h"
#include "nop_rehearsal.h"
#include "wired.h"
#include "usb_pages.h"
namespace hesufs {
// Unpublished tables: no hardware context, no register access, no DMA.
// Domain is a local model only and must never escape the rehearsal.
struct Check133 {
    uint32_t stage, verified, cleared, slotsChecked, clean, nopMask;
};
template <class Kernel> class Rehearsal : public Wired<Kernel>, public Aperture {
    Tables tables;
    Check133 &r;
    bool update(uint64_t a, size_t n, bool remove) {
        return tables.update(a, n, remove, [](uint64_t, size_t) { return true; });
    }

  public:
    explicit Rehearsal(Check133 &result) : r(result) {}
    bool active(const Domain &) { return tables.root() != 0; }
    bool mapCoherentRW(uint64_t a, uint64_t p) { return tables.mapCoherentRW(a, p); }
    bool translateRW(uint64_t a, uint64_t &p) { return tables.translateRW(a, p); }
    bool commit(uint64_t a, size_t n) { return update(a, n, false); }
    bool unmapAndDrain(uint64_t a, size_t n) {
        if (!update(a, n, true))
            return false;
        r.cleared += n / 4096;
        return true;
    }
    bool publishCoherent(const Memory &) { return true; }
    // Both roots are private. The local identity never enters a live registry.
    bool peerCheck(const Memory &m){
        Wired<Kernel> usb;
        Tables peer;
        auto root=usb.buildRoot(peer,0xa0000000);
        if(!root)return false;
        auto event=usb.pin(4096);
        auto trb=event?usb.pin(4096):nullptr;
        bool ok=[&](){
            UsbPages guard;
            const auto id=uintptr_t(&usb);
            const auto pa=peer.root();
            uint64_t e=0,t=0;
            if(!trb || !usb.physical(event,e) || !usb.physical(trb,t) ||
               !peer.mapCoherentRW(0xa0000000,e) || !peer.mapCoherentRW(0xa0001000,t) ||
               !guard.bind(usb,id,pa,root,event,trb))return false;
            for(unsigned i=0;i<4;i++)
                if(guard.excludes(id,pa,peer.tablePage(i)) ||
                   !guard.excludes(id,pa,tables.tablePage(i)))return false;
            if(guard.excludes(id,pa,e) || guard.excludes(id,pa,t))return false;
            unsigned count=0;
            for(unsigned i=0;i<Count;i++){
                for(size_t off=0;off<rounded(i);off+=4096){
                    uint64_t page=0;
                    if(!this->physical(m.pool[i].cpu+off,page) ||
                       !guard.excludes(id,pa,page))return false;
                    ++count;
                }
            }
            return count==28 && guard.matches(id,pa);
        }();
        if(trb)usb.unpin(trb,4096);
        if(event)usb.unpin(event,4096);
        usb.unpin(root,16384);
        return ok && usb.empty();
    }
    void run(bool peer=false) {
        r = {};
        r.stage = 1;
        constexpr uint64_t start = 1ULL << 32;
        Domain model = {0x60, 1, true, true, true, true, true, (1ULL << 40) - 1};
        if (!attach(start, length(), model))
            return;
        auto root = this->buildRoot(tables, start);
        if (!root) {
            r.clean = this->empty();
            return;
        }
        r.stage = 2;
        Memory m{};
        Mapping<Rehearsal> ops{*this};
        if (prepare(ops, m, model)) {
            r.stage = 3;
            for (unsigned i = 0; i < Count; i++) {
                auto b = m.pool[i];
                for (size_t off = 0; off < rounded(i); off += 4096)
                    if (ops.matches(model, b.cpu + off, b.iova + off))
                        ++r.verified;
            }
            for (unsigned i = 0; i < slots; i++) {
                auto p = m.pool[Transfer].cpu + i * 32;
                uint64_t addr = get32(p + 16) | (uint64_t(get32(p + 20)) << 32);
                unsigned k = i ? Data : Management;
                size_t offset = i ? (i - 1) * stride : 0;
                size_t length = i ? stride : bytes[Management];
                bool ok = addr == m.pool[k].iova + offset;
                // Each slot can straddle two unrelated physical frames.
                for (size_t pos = 0; ok && pos < length;) {
                    uint64_t bus = addr + pos, target = 0;
                    size_t inPage = bus & 4095, n = 4096 - inPage;
                    if (n > length - pos) n = length - pos;
                    auto cpu = m.pool[k].cpu + offset + pos;
                    ok = translateRW(bus - inPage, target) &&
                         Kernel::translate(cpu) == target + inPage &&
                         Kernel::translate(cpu + n - 1) == target + inPage + n - 1;
                    pos += n;
                }
                if (ok) ++r.slotsChecked;
            }
            if(r.verified==28 && r.slotsChecked==32){
                PrivateNop transport;
                r.nopMask=transport.run(m);
                if(peer && peerCheck(m))r.nopMask|=8;
            }
            for (unsigned i = Count; i; i--)
                ops.release(m.pool[i - 1], rounded(i - 1));
            if (r.verified == 28 && r.slotsChecked == 32 && r.cleared == 28 && r.nopMask == (peer?15u:7u))
                r.stage = 4;
        }
        this->unpin(root, 16384);
        r.clean = this->empty();
        if (r.stage == 4 && r.clean)
            r.stage = 8;
    }
};
} // namespace hesufs
