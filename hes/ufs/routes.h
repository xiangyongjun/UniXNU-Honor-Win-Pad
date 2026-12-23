#pragma once
#include <stdint.h>
namespace hesufs {
// D132 non-extended stream matching. Inspect GR0 only, never dereference a
// bank merely because a stream refers to it.
struct Routes {
    uint32_t valid = 0, usbMatches = 0, usbSmr = 0, usbRoute = 0, ufsMatches = 0, ufsRoute = 0;
    uint32_t bankZero = 0, errors = 0, changed = 0;
    bool distinct(unsigned expectedUfs) const {
        return !errors && !changed && ufsMatches == 1 && ufsRoute == expectedUfs &&
               usbMatches == 1 && usbSmr == 0x80000040 && usbRoute < 81 && usbRoute != expectedUfs;
    }
};
// Indices in the SMR/S2CR arrays are independent of both the SID and CB.
// A QUP-only transfer does not need to take ownership of the GPI master.
struct TouchRoutes {
    static constexpr unsigned none=116;
    unsigned gpi=4,qup=5;
    bool dual() const {return gpi!=none;}
    static bool idle(unsigned v){
        // The firmware leaves FAULT routes with their former CB number.
        return !v || ((v&~255u)==0x20000 && (v&255u)<81);
    }
};
struct Inventory {
    uint32_t match[116]{}, route[116]{};
    // Only the desktop's late GPI owner may extend a pinned snapshot.
    // Never infer ownership from a new match seen during a route walk.
    // Live HES DT: GPI1 reads TREs and QUP1 SE2 may master data. Both
    // have the same restricted IOVA window, never the storage domain.
    static constexpr unsigned gpiSlot=4, gpiMatch=0x800000b6, gpiBank=4;
    static constexpr unsigned qupSlot=5, qupMatch=0x800000a3;
    unsigned gpi=0;
    bool vacant(unsigned pos,unsigned sid) const {
        return pos>=4 && pos<116 && !route[pos] &&
               (!match[pos] || match[pos]==(sid&0x7fff));
    }
    bool canPinGpi(TouchRoutes p={}) const {
        if(gpi || p.gpi==p.qup || !vacant(p.qup,qupMatch) ||
           (p.dual() && !vacant(p.gpi,gpiMatch)))return false;
        for(unsigned i=0;i<116;++i){
            const unsigned m=match[i];
            if(!(m>>31))continue;
            if((p.dual() && !((gpiMatch^m)&~(m>>16)&0x7fff)) || !((qupMatch^m)&~(m>>16)&0x7fff) ||
               (route[i]&0x300ff)==gpiBank)return false;
        }
        return true;
    }
    template<class Read> bool chooseTouch(TouchRoutes &p,bool dual,Read read) const {
        auto find=[&](unsigned sid,unsigned exclude){
            unsigned spare=TouchRoutes::none;
            for(unsigned i=4;i<116;i++){
                if(i==exclude || !vacant(i,sid))continue;
                if(!match[i] && spare!=TouchRoutes::none)continue;
                if(read(0x800+4*i)!=match[i] || !TouchRoutes::idle(read(0xc00+4*i)))continue;
                if(match[i])return i;
                spare=i;
            }
            return spare;
        };
        p.gpi=dual?find(gpiMatch,TouchRoutes::none):TouchRoutes::none;
        p.qup=find(qupMatch,p.gpi);
        return p.dual()==dual && canPinGpi(p);
    }
    void pinGpi(TouchRoutes p={}){
        if(p.dual()){match[p.gpi]=gpiMatch;route[p.gpi]=gpiBank;}
        match[p.qup]=qupMatch;route[p.qup]=gpiBank;gpi=1u+unsigned(p.dual());
    }
    unsigned expected(bool usb)const{return 2u+unsigned(usb)+gpi;}
    template <class Read> Routes inspect(Read read, bool record) {
        return scan(read, record, false);
    }
    // Root reads hold diskLock. EP0 owns a separate snapshot for the life
    // of its lease. Check every slot against its pinned value. Only skip the
    // adjacent second read of an already matching, disabled SMR. Live routes
    // and controller identity still get two samples during each comparison.
    template <class Read> Routes comparePinned(Read read) {
        return scan(read, false, true);
    }
private:
    template <class Read> Routes scan(Read &read, bool record, bool pinnedRead) {
        Routes out{};
        auto valid = [&]() {
            return read(0x20) == 0x4c017e74 && read(0x24) == 0x60000051 && read(0x28) == 0x5211 &&
                   read(0) == 0x002d0406 && !read(0x48);
        };
        if (!valid()) {
            out.errors = 1;
            return out;
        }
        for (unsigned i = 0; i < 116; i++) {
            unsigned m = 0x800 + i * 4, r = 0xc00 + i * 4;
            uint32_t s = read(m);
            if (s == UINT32_MAX) {
                out.errors |= 2;
                return out;
            }
            if (pinnedRead && !(s >> 31) && s == match[i] && !route[i])
                continue;
            uint32_t target = (s >> 31) ? read(r) : 0;
            if (read(m) != s || ((s >> 31) && read(r) != target)) {
                out.errors |= 4;
                return out;
            }
            if (record) {
                match[i] = s;
                route[i] = target;
            } else if (match[i] != s || route[i] != target)
                ++out.changed;
            if (!(s >> 31))
                continue;
            out.valid++;
            auto type = (target >> 16) & 3;
            if (type == 3 || (!type && (target & 255) >= 81))
                out.errors |= 8;
            if (!type && !(target & 255))
                ++out.bankZero;
            auto hits = [&](unsigned sid) { return !((s ^ sid) & ~(s >> 16) & 0x7fff); };
            if (hits(0x60)) {
                if (i || s != 0x80000060)
                    out.errors |= 16;
                out.ufsMatches++;
                out.ufsRoute = target;
            }
            if (hits(0x40)) {
                if (!out.usbMatches) {
                    out.usbSmr = s;
                    out.usbRoute = target;
                }
                out.usbMatches++;
            }
        }
        if (!valid())
            out.errors |= 32;
        return out;
    }
};
} // namespace hesufs
