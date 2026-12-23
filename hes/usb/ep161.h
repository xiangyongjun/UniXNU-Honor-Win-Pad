#pragma once
#include "control160.h"
namespace hesusb {
// Logical transfer stages. The DWC3 adapter supplies completed SETUP bytes,
// handles NOT_READY and TRB ownership, and passes actual completed lengths.
class Ep161 {
    Control160::Reply reply{};
    bool reportRead=false;
public:
    enum Phase { setup, dataIn, statusOut, statusIn, stalled };
    Phase phase=setup;
    const Control160::Reply &response()const{return reply;}
    // A new SETUP superseded a diagnostic read. DWC3 still needs the OUT
    // status stage after interrupted IN data. Never acknowledge this report.
    bool supersedeReport(Control160 &c){
        if(!reportRead || !c.config || c.pending!=Control160::none)return false;
        if(phase==dataIn){reportRead=false;phase=statusOut;return true;}
        if(phase==statusOut){cancel(c);return true;}
        return false;
    }
    void cancel(Control160 &c){
        c.complete(false);reportRead=false;phase=setup;reply={};
    }
    void begin(Control160 &c,const uint8_t *s,unsigned size,uint16_t vid,uint16_t pid,
               const Report154 *record){
        cancel(c);
        reply=c.setup(s,size,vid,pid,record);
        phase=reply.action==Control160::data?dataIn:
            reply.action==Control160::status?statusIn:stalled;
        reportRead=phase==dataIn && s[0]==0xc0 && s[1]==0x5a && reply.size==96;
    }
    bool finish(Control160 &c,bool in,unsigned actual,bool &done){
        if(phase==dataIn && in && actual==reply.size){phase=statusOut;return true;}
        if(!actual && ((phase==statusIn && in) || (phase==statusOut && !in))){
            c.complete(true);
            if(reportRead)done=true;
            reportRead=false;phase=setup;
            return true;
        }
        cancel(c);return false;
    }
};
}
