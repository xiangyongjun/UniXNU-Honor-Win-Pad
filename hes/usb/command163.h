#pragma once
#include "trb162.h"
namespace hesusb {
// One control pipe on an already configured device. The backend owns both
// EP0 directions and checks the lease on each ordered register access.
// Arguments to writeParam are logical PAR numbers, not byte offsets.
class Command163 {
    Trb162 trb;
    bool active=false,started=false;
    unsigned dir=0;
public:
    enum Error { ok, busy, ownership, descriptor, timeout, rejected, sequence, reset };
    Error error=ok;
    unsigned resource=0;
    uint32_t firstOut=0,lastCommand=0;
    Command163()=default;
    explicit Command163(bool stream):trb(stream){}
    unsigned superseded()const{return trb.superseded;}
    unsigned descriptorFault()const{return trb.fault==Trb162::clean?Trb162::badArm:trb.fault;}
    Command163(const Command163&)=delete;
private:
    bool fail(Error e){if(error==ok)error=e;return false;}
    template<class IO> bool submit(IO &io,unsigned d){
        if(error!=ok || active)return fail(sequence);
        uint32_t cmd=0;
        if(!io.readCmd(d,cmd) || cmd==~0u)return fail(ownership);
        if(cmd&0x400)return fail(busy);
        if(!trb.arm(io.transfer,d))return fail(descriptor);
        if(!io.writeParam(d,0,0) || !io.writeParam(d,1,Trb162::bus) ||
           !io.writeParam(d,2,0) || !io.writeCmd(d,0x406))return fail(ownership);
        for(unsigned i=0;i<100;++i){
            if(!io.readCmd(d,cmd) || cmd==~0u)return fail(ownership);
            if(!(cmd&0x400)){
                lastCommand=cmd;
                if(!d && !firstOut)firstOut=cmd;
                // EP0 OUT owns resource zero on DWC3. Active state is
                // tracked separately, including the OUT status stage.
                if((cmd&0xf00f)!=6 || (d && !((cmd>>16)&127)))return fail(rejected);
                resource=(cmd>>16)&127;
                active=true;dir=d;
                return true;
            }
            io.waitOneUs();
        }
        return fail(timeout);
    }
public:
    // A bus reset with a submitted TRB requires full halt and a new queue.
    bool cancel(){return !started || fail(reset);}
    template<class IO> bool connect(IO &io){
        if(started)return fail(sequence);
        started=true;
        return submit(io,0);
    }
    template<class IO> bool event(IO &io,uint32_t w,Control160 &c,bool &done,bool repeat=false){
        if(!started || error!=ok || (w&1) || ((w>>1)&31)>1)return fail(sequence);
        unsigned d=(w>>1)&1,kind=(w>>6)&15;
        if(kind==3){
            unsigned stage=(w>>12)&3;
            if(stage==1 && active && d==dir && trb.phase()==Ep161::dataIn)return true;
            if(stage!=2 || active || trb.phase()!=(d?Ep161::statusIn:Ep161::statusOut))
                return fail(sequence);
            return submit(io,d);
        }
        if(kind!=1 || !active || dir!=d)return fail(sequence);
        if(!trb.complete(w,c,done,io.vid,io.pid,&io.report))return fail(descriptor);
        active=false;resource=0;
        switch(trb.phase()){
        case Ep161::dataIn:return submit(io,1);
        case Ep161::statusIn:
        case Ep161::statusOut:return true;
        case Ep161::setup:return (done && !repeat) || submit(io,0);
        default:return fail(sequence);
        }
    }
};
}
