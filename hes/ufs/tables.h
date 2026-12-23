#pragma once
#include "aperture.h"
namespace hesufs {
// Private AArch64 stage-1 tables, 4 KiB granule, MAIR[1] = normal WB.
// No inherited tables. The descriptor window starts in one 2 MiB span.
// Caller owns zeroed, pinned, coherent table pages and serializes access.
class Tables {
  public:
    struct Page {
        volatile uint64_t *va;
        uint64_t pa;
    };

  private:
    Page pages[4]{};
    Page additional[3]{};
    unsigned extraLeaves=0;
    uint64_t occupied=0;
    uint32_t livePages[64]{};
    unsigned levels = 0, inputBits = 0;
    uint64_t base = 0, limit = 0;
    size_t span=Aperture::length();
    bool poisoned = false;
    static constexpr uint64_t flags = (3ULL << 53) | 0xf47; // XN, nG, AF, IS, RW, index 1, page
    static unsigned index(uint64_t bus, unsigned shift) { return (bus >> shift) & 511; }
    bool range(uint64_t bus, size_t n) const {
        return levels && !poisoned && n && n <= span && !((bus | n) & 4095) &&
               bus >= base && bus - base <= span - n;
    }
    const Page &terminal(uint64_t bus) const {
        unsigned bank=unsigned((bus>>21)-(base>>21));
        return bank?additional[bank-1]:pages[levels-1];
    }
    bool path(uint64_t bus) const {
        if((bus>>21)-(base>>21)>extraLeaves)return false;
        for (unsigned i = 0; i + 1 < levels; i++) {
            unsigned shift = 12 + 9 * (levels - 1 - i);
            const auto &next=i+2==levels?terminal(bus):pages[i+1];
            if (pages[i].va[index(bus, shift)] != (next.pa | 3))
                return false;
        }
        return true;
    }
    volatile uint64_t &leaf(uint64_t bus) const { return terminal(bus).va[index(bus, 12)]; }
    bool tableAddress(uint64_t pa) const {
        for(unsigned i=0;i<levels;i++)if(pa==pages[i].pa)return true;
        for(unsigned i=0;i<extraLeaves;i++)if(pa==additional[i].pa)return true;
        return false;
    }

  public:
    Tables() = default;
    Tables(const Tables &) = delete;
    bool build(const Page *pool, unsigned count, unsigned ias, unsigned oas, uint64_t start) {
        if (levels || !pool || ias < 32 || ias > 48 || oas < 32 || oas > 48 ||
            count != (ias <= 39 ? 3u : 4u) || !start || (start & 4095) ||
            start > (1ULL << ias) - Aperture::length() ||
            (start & 0x1fffff) > 0x200000 - Aperture::length())
            return false;
        uint64_t max = (1ULL << oas) - 1;
        for (unsigned i = 0; i < count; i++) {
            auto p = pool[i];
            if (!p.va || !p.pa || ((uintptr_t(p.va) | p.pa) & 4095) || p.pa > max)
                return false;
            for (unsigned j = 0; j < i; j++)
                if (pool[j].va == p.va || pool[j].pa == p.pa)
                    return false;
            for (unsigned j = 0; j < 512; j++)
                if (p.va[j])
                    return false;
        }
        base = start;
        limit = max;
        levels = count;
        inputBits = ias;
        for (unsigned i = 0; i < count; i++)
            pages[i] = pool[i];
        for (unsigned i = count - 1; i > 0; i--)
            pages[i - 1].va[index(base, 12 + 9 * (count - i))] = pages[i].pa | 3;
        return true;
    }
    bool hesGeometry() const {return inputBits==40 && limit==((1ULL<<36)-1) && !poisoned;}
    uint64_t root() const { return levels && !poisoned ? pages[0].pa : 0; }
    uint64_t tablePage(unsigned i) const {return root() && i<levels?pages[i].pa:0;}
    uint64_t window() const { return root() ? base : 0; }
    // Called with fresh, wired pages before enabling the context. The
    // three new L3s and the original L3 share the same L2 and ASID.
    bool addClientLeaves(const Page (&more)[3]){
        if(!root() || !hesGeometry() || levels!=4 || extraLeaves || occupied ||
           (base&0x1fffff) || index(base,21)>508)return false;
        for(unsigned i=0;i<3;i++){
            const auto &p=more[i];
            if(!p.va || !p.pa || ((uintptr_t(p.va)|p.pa)&4095) || p.pa>limit ||
               tableAddress(p.pa) || pages[2].va[index(base,21)+i+1])return false;
            for(unsigned j=0;j<levels;j++)if(p.va==pages[j].va)return false;
            for(unsigned j=0;j<i;j++)if(p.va==more[j].va || p.pa==more[j].pa)return false;
            for(unsigned j=0;j<512;j++)if(p.va[j])return false;
        }
        for(unsigned i=0;i<3;i++){
            additional[i]=more[i];
            pages[2].va[index(base,21)+i+1]=more[i].pa|3;
        }
        extraLeaves=3;return true;
    }
    // The owner must grant the whole contiguous extension.
    bool extendWindow(uint64_t first,size_t bytes,uint64_t mask){
        if(!hesGeometry() || !root() || span!=Aperture::length() || !bytes ||
           (bytes&4095) || first!=base+span || first>mask || bytes-1>mask-first ||
           bytes>0x200000*(1+extraLeaves)-(base&0x1fffff)-span ||
           !path(first) || !path(first+bytes-1))return false;
        for(size_t i=0;i<bytes;i+=4096)if(leaf(first+i))return false;
        span+=bytes;return true;
    }
    // All mappings are serialized by the domain owner. Check
    // the entire list first so an unavailable slice has no PTEs to unwind.
    bool mapCoherentPages(uint64_t bus, const uint64_t *list, unsigned n) {
        if (!list || !n || n > 512 || !range(bus, size_t(n)*4096) || !path(bus) ||
            !path(bus+(n-1)*4096))return false;
        uint64_t candidates=0;
        auto bit=[](uint64_t pa){return 1ull<<(((pa>>12)^(pa>>19))&63);};
        for(unsigned j=0;j<n;j++){
            uint64_t pa=list[j];
            if(!pa || (pa&4095) || pa>limit || leaf(bus+j*4096))return false;
            if(tableAddress(pa))return false;
            if(candidates&bit(pa))
                for(unsigned i=0;i<j;i++)if(list[i]==pa)return false;
            candidates|=bit(pa);
        }
        // The bitmap only skips impossible matches. A collision always
        // compares the full physical page, including addresses above 4 GiB.
        // Only the table owner adds or removes mappings. Small random
        // requests often occupy just one page of a 28-page lease.
        for(auto groups=occupied;groups;groups&=groups-1){
            unsigned group=__builtin_ctzll(groups);
            for(auto pages=livePages[group];pages;pages&=pages-1){
                size_t off=(group*32u+__builtin_ctz(pages))*4096u;
                uint64_t pte=leaf(base+off);
                if(!pte || !(candidates&bit(pte)))continue;
                for(unsigned j=0;j<n;j++)if((pte&limit&~4095ull)==list[j])return false;
            }
        }
        for(unsigned j=0;j<n;j++){
            unsigned page=unsigned((bus-base)>>12)+j;
            leaf(bus+j*4096)=list[j]|flags;
            livePages[page>>5]|=1u<<(page&31);
            occupied|=1ull<<(page>>5);
        }
        return true;
    }
    bool mapCoherentRW(uint64_t bus, uint64_t pa) {
        return mapCoherentPages(bus,&pa,1);
    }
    bool translateRW(uint64_t bus, uint64_t &pa) const {
        if (!range(bus, 4096) || !path(bus))
            return false;
        auto v = leaf(bus);
        auto addr = v & limit & ~4095ULL;
        if (!addr || v != (addr | flags))
            return false;
        if(tableAddress(addr))return false;
        pa = addr;
        return true;
    }
    template <class Sync> bool update(uint64_t bus, size_t n, bool remove, Sync sync) {
        if (!range(bus, n))
            return false;
        uint64_t pa = 0;
        for (size_t off = 0; off < n; off += 4096)
            if (!translateRW(bus + off, pa))
                return false;
        if (remove){
            for(size_t off=0;off<n;off+=4096){
                unsigned page=unsigned((bus+off-base)>>12);
                leaf(bus+off)=0;
                livePages[page>>5]&=~(1u<<(page&31));
                if(!livePages[page>>5])occupied&=~(1ull<<(page>>5));
            }
        }
        // Sync publishes PTEs and waits for domain invalidation completion.
        if (!sync(bus, n)) {
            poisoned = true;
            return false;
        }
        return true;
    }
};
} // namespace hesufs
