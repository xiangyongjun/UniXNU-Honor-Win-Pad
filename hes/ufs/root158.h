#pragma once
#include "tables.h"
#include "context-io.h"

namespace hesufs {
// A disabled CB3 round trip only. The platform must own the bank, ASID
// and stream slot, hold the lock and retain the pages until a clean result.
// No stream attachment, translation enable or DMA is performed here.
struct Root158 {
    enum Result { denied, restored, mismatch, quarantine };
    template<class IO,class Lease>
    static Result probe(IO &io,Lease &owner,const Tables &t,uint64_t event){
        constexpr uint64_t window=0xa0000000, tag=3ULL<<48;
        uint64_t translated=0;
        const auto root=t.root();
        if(!t.hesGeometry() || t.window()!=window || !root || root>>36 ||
           (root&4095) || !event || !t.translateRW(window,translated) ||
           translated!=event)return denied;
        for(unsigned i=1;i<Aperture::length()/4096;i++)
            if(t.translateRW(window+4096*i,translated))return denied;
        auto idle=[&](){
            return owner.ownsDetachedUsb3(io,t,event) &&
                   io.readGr1(12)==0x100ff && io.readGr1(0x80c)==1 &&
                   io.contextRead(0)==0xe0 && io.contextRead(0x10)==0x60 &&
                   !io.contextRead(0x30) && !io.contextRead(0x38) &&
                   !io.contextRead(0x3c) && !io.readContext64(0x28) &&
                   io.faultStatus()==0x400;
        };
        if(!idle() || io.readContext64(0x20) || !io.publishTables(root) ||
           !idle() || io.readContext64(0x20))return denied;
        auto uncertain=[&](){
            owner.quarantineUsb3();
            return quarantine;
        };
        const uint64_t intended=tag|root;
        io.writeContext64(0x20,intended);
        if(!idle())return uncertain();
        const uint64_t observed=io.readContext64(0x20);
        if(!idle() || io.readContext64(0x20)!=observed)return uncertain();
        // Restore only under the original exclusive lease, including when
        // the register ignored the write or discarded high address bits.
        io.writeContext64(0x20,0);
        if(!idle() || io.readContext64(0x20) || !idle() || io.readContext64(0x20))
            return uncertain();
        return observed==intended ? restored : mismatch;
    }
};
}
