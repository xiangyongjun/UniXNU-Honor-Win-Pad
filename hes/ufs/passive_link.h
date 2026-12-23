#pragma once
#include "link_handoff.h"
namespace hesufs {
// D121 observations have no owner witness. No submission or lease API here.
class PassiveLink {
    Inventory inventory{};
    LinkHandoff::Capture first{};
    bool recorded=false;
public:
    struct Result {
        LinkHandoff::Status status;
        Snapshot hci;
        Routes routes;
    };
    // Display only. Never use as a lease or as proof of DMA access.
    static uint32_t evidence(const Routes &r,uint64_t tr,uint64_t tm){
        unsigned flags=(r.distinct(0)?1u:0u) | (r.bankZero==1?2u:0u) |
            (tr && !(tr&4095) && tr<(1ULL<<36)-4096 && tm==tr+4096?4u:0u) |
            (r.usbSmr==0x80000040?8u:0u);
        return (r.valid<<24)|(r.usbMatches<<16)|((r.usbRoute&255)<<8)|flags;
    }
    // Only expose the stable peer of slot 0 after a successful second pass.
    unsigned peer(const Result &r,unsigned out[2]) const {
        out[0]=out[1]=0;
        if(!recorded || r.status!=LinkHandoff::unowned || r.routes.valid!=2 ||
           r.routes.errors || r.routes.changed || inventory.match[0]!=0x80000060 ||
           inventory.route[0])return 0;
        unsigned slot=0;
        for(unsigned i=1;i<116;++i)if(inventory.match[i]>>31){
            if(slot)return 0;
            slot=i;
        }
        if(slot){
            out[0]=inventory.match[slot];
            out[1]=inventory.route[slot];
        }
        return slot;
    }
    template<class Hci,class Gr>
    Result capture(unsigned pass,Hci hci,Gr gr,uint64_t tr,uint64_t tm,
                   uint32_t cbar,uint32_t mode,uint32_t fsr,uint32_t priorIs,bool stable) {
        if(pass==1) recorded=false;
        if(!stable) return {LinkHandoff::changed,{}, {}};
        auto snap=sample(hci);
        auto routes=inventory.inspect(gr,pass==1);
        if(pass==1 && !routes.errors) routes=inventory.inspect(gr,false);
        LinkHandoff::Capture c{};
        c.hci=snap;c.routes=routes;c.transfer=tr;c.task=tm;
        c.cbarType=(cbar>>16)&3;c.sctlr=mode;c.fsr=fsr;
        auto state=LinkHandoff::inspectPassive(c);
        if(state==LinkHandoff::unowned && (priorIs!=snap.is ||
           hci(0x50)!=uint32_t(tr) || hci(0x54)!=(tr>>32) ||
           hci(0x70)!=uint32_t(tm) || hci(0x74)!=(tm>>32) ||
           hci(0x20)!=snap.is || hci(0x58) || hci(0x78)))
            state=LinkHandoff::changed;
        if(pass==1){
            first=c;
            recorded=state==LinkHandoff::unowned;
        }else if(state==LinkHandoff::unowned &&
            (pass!=2 || !recorded || first.transfer!=tr || first.task!=tm || first.hci.is!=snap.is))
            state=LinkHandoff::changed;
        return {state,snap,routes};
    }
};
}
