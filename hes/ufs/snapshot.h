#pragma once
#include <stdint.h>
namespace hesufs {
struct Snapshot {
    uint32_t ver,cap,hcs,ahit,hce,mcq,tr,tm,tdb,mdb,ie,is;
    // Bit order follows the fields above. This compares the YLP boot
    // signature only. It does not establish ownership or DMA reachability.
    uint32_t mismatch() const {
        return (ver!=0x400) | ((cap!=0xd5c7031f)<<1) | ((hcs!=0x10f)<<2) |
               ((ahit!=0)<<3) | ((hce!=1)<<4) | ((mcq!=0)<<5) |
               ((tr!=1)<<6) | ((tm!=0)<<7) | ((tdb!=0)<<8) |
               ((mdb!=0)<<9) | ((ie!=0)<<10) | ((is!=0x400)<<11);
    }
    bool inherited() const {return mismatch()==0;}
};
template<class Read> Snapshot sample(Read read){
    return {read(8),read(0),read(0x30),read(0x18),read(0x34),read(0x300),
            read(0x60),read(0x80),read(0x58),read(0x78),read(0x24),read(0x20)};
}
// Each halfword reports one observation, never an ownership grant.
struct LateHci {
    uint64_t transfer=0, task=0;
    template<class Read> uint32_t compare(Read read) const {
        if(!transfer || (transfer&4095) || transfer>=(1ULL<<36)-4096 ||
           task!=transfer+4096) return 0xffffffffu;
        auto once=[&](){
            uint32_t flags=sample(read).mismatch();
            if(read(0x50)!=uint32_t(transfer)) flags|=1u<<12;
            if(read(0x54)!=uint32_t(transfer>>32)) flags|=1u<<13;
            if(read(0x70)!=uint32_t(task)) flags|=1u<<14;
            if(read(0x74)!=uint32_t(task>>32)) flags|=1u<<15;
            return flags;
        };
        uint32_t first=once();
        return first | (once()<<16);
    }
};
}
