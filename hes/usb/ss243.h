#pragma once
#include <stdint.h>
namespace hesusb {
// HES-W00 live.dtb /soc/ssphy@88e8000, QMP v8 USB PCS. Never write the
// combo PHY, its DP bank or the PIPE branch. BD adds the common control page.
struct Ss243 {
    using Page=volatile const uint32_t *;
    static constexpr unsigned commonPage=0x88e8000,page=commonPage+0x1000,valid=0x800;
    enum Error : unsigned { missing=0, mapError=1, power=2, fabric=3, auxClock=4,
        badId=5, badControl=6, badPcs=7, changed=8, repeated=9,
        badHardware=10, badCommon=11 };
    Page gcc,aux,q,pcs;
    Page common=nullptr;
    unsigned guard() const {
        if(!gcc || !aux || !q || !pcs)return mapError;
        // Match the two GDSC and interconnect checks used by Usb149/150.
        if(gcc[1]!=0xfa22f800u || aux[6]!=0xfa222800u)return power;
        if(gcc[6]!=0x08000001u || gcc[36]!=0x08000001u || gcc[37]!=0x08000001u)
            return fabric;
        if((gcc[26]&0x80000001u)!=1 || (gcc[27]&0x80000001u)!=1)return auxClock;
        return 0;
    }
    template<class Sync> __attribute__((noinline)) unsigned sample(Page d,Sync sync) const {
        if(!d)return mapError;
        unsigned last=0;
        for(unsigned pass=0;pass<2;++pass){
            sync();
            if(unsigned err=guard())return err;
            if(d[72]!=0x33313130u)return badId;
            unsigned pipe=gcc[28],mux=q[0x808/4],ss=q[0x830/4],ctl=d[176];
            if(pipe==~0u || mux==~0u || ss==~0u || ctl==~0u)return badControl;
            sync();
            if(unsigned err=guard())return err;
            unsigned rst=pcs[0xe00/4],status=pcs[0xe14/4];
            unsigned pwr=pcs[0xe40/4],start=pcs[0xe44/4];
            sync();
            if(unsigned err=guard())return err;
            if(rst==~0u || status==~0u || pwr==~0u || start==~0u)return badPcs;
            unsigned v=valid|(rst&1)|((pwr&1)<<1)|((start&3)<<2)|((status&64)>>2)|
                ((pipe&1)<<5)|((pipe>>31)<<6)|(((ss>>24)&1)<<7)|((ctl>>31)<<8)|
                (((ctl>>17)&1)<<9)|(((mux&0x109)==9)?1024u:0u);
            if(pass && v!=last)return changed;
            last=v;
        }
        return last;
    }
    // Keep the same BC preconditions. Cross-check the PCS reset bit and
    // reject an inaccessible common bank instead of assuming a reset source.
    template<class Sync> __attribute__((noinline)) unsigned combo(Page d,Sync sync) const {
        if(!common)return mapError;
        unsigned prior=sample(d,sync);
        if(!(prior&valid))return prior;
        unsigned last=0;
        for(unsigned pass=0;pass<2;++pass){
            sync();
            if(unsigned err=guard())return err;
            if(d[72]!=0x33313130u)return badId;
            unsigned hw=d[0x14c/4]; // GHWPARAMS3.SSPHY_IFC, not negotiated speed
            if(!hw || hw==~0u || d[0x140/4]!=0x4020400au)return badHardware;
            sync();
            if(unsigned err=guard())return err;
            unsigned mode=common[0],rst=common[1],pwr=common[2],ovrd=common[0x1c/4];
            unsigned pcsReset=pcs[0xe00/4];
            sync();
            if(unsigned err=guard())return err;
            if(mode==~0u || rst==~0u || pwr==~0u || ovrd==~0u)return badCommon;
            if(pcsReset==~0u)return badPcs;
            if((pcsReset^prior)&1)return changed;
            unsigned v=valid|(hw&3)|((mode&3)<<2)|((rst&1)<<4)|((pwr&1)<<5)|
                ((ovrd&15)<<6)|((pcsReset&1)<<10);
            if(pass && v!=last)return changed;
            last=v;
        }
        return last;
    }
};
}
