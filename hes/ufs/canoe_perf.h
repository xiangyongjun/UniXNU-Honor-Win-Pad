#pragma once
#include <stdint.h>
namespace hesufs {
// One AP owner of PDP TX channel 0. Never recycle an unanswered transaction.
struct CanoeGovernor {
    bool boosted=false,hot=false;
    unsigned hold=0;
    unsigned select(bool desktop,unsigned commands,int peak,bool fault){
        if(peak<0 || peak>=850)hot=true;
        else if(peak<750)hot=false;
        if(fault || hot){hold=0;boosted=false;return 0;}
        // Cover short CPU-only decode and service startup gaps between reads.
        // Four 50 ms boot samples, cancelled immediately on desktop or fault.
        if(!desktop){
            if(commands){hold=4;return 2;}
            if(hold){--hold;return 2;}
            return 0;
        }
        hold=0;
        if(commands>128)boosted=true;
        else if(commands<64)boosted=false;
        return unsigned(boosted);
    }
    static unsigned khz(unsigned mode,unsigned domain){
        return mode==2?4500000u:mode==1?(domain?2668800u:2496000u):0;
    }
};
struct CanoePerf {
    struct Opp { unsigned code,khz; };
    struct Domain {
        Opp table[128]{};
        unsigned count=0,cap=0,original=0,requested=0,current=0,rate=0;
        bool owned=false,limits=false;
        unsigned frequency(unsigned code) const {
            for(unsigned i=0;i<count;i++)if(table[i].code==code)return table[i].khz;
            return 0;
        }
    } cpu[2]{};
    unsigned rx[24]{},words=0,token=0,version=0,error=0,changes=0;
    bool fail(unsigned n){if(!error)error=n;return false;}
    template<class IO> bool call(IO &io,unsigned id,unsigned n=0,unsigned d=0,unsigned arg=0){
        if(error)return false;
        if(io.read(4)!=1)return fail(0x100|id);
        unsigned h=((++token&1023)<<18)|(0x13<<10)|id;
        io.write(4,0);io.write(16,0);io.write(20,4+4*n);io.write(24,h);
        if(n)io.write(28,d);
        if(n>1)io.write(32,arg);
        io.ring();
        for(unsigned i=0;i<1000;i++){
            unsigned st=io.read(4);
            if(!st){io.delay(10);continue;}
            unsigned len=io.read(20);
            if(st!=1 || io.read(24)!=h || len<8 || len>128 || (len&3))return fail(0x200|id);
            if(io.read(28))return fail(0x300|id);
            words=(len-8)/4;
            for(unsigned k=0;k<words;k++)rx[k]=io.read(32+4*k);
            return true;
        }
        return fail(0x400|id);
    }
    template<class IO> bool probe(IO &io){
        if(!call(io,0) || words!=1 || (rx[0]>>16)!=4)return fail(1);
        version=rx[0];
        if(!call(io,1) || !words || (rx[0]&65535)<2)return fail(2);
        for(unsigned d=0;d<2;d++){
            Domain &a=cpu[d];
            if(!call(io,3,1,d) || words<8 || !(rx[0]&(1u<<30)) || !rx[2] || !rx[3])return fail(3);
            bool indexed=rx[0]&(1u<<25);
            a.limits=rx[0]>>31;
            unsigned freq=rx[2],level=rx[3];
            a.rate=rx[1]&65535;
            a.cap=freq<4500000?freq:4500000;
            unsigned left=0;
            do {
                if(!call(io,4,2,d,a.count) || !words)return fail(4);
                unsigned n=rx[0]&65535,remaining=rx[0]>>16;
                if(!n || n>4 || words!=1+n*5 || a.count+n+remaining>128 ||
                   (left && left!=n+remaining))return fail(5);
                for(unsigned j=0;j<n;j++){
                    auto p=rx+1+5*j;
                    unsigned code=indexed?p[4]:p[0];
                    uint64_t khz=indexed?p[3]:uint64_t(p[0])*freq/level;
                    if(!khz || khz>0xffffffffu || a.frequency(code))return fail(6);
                    a.table[a.count++]={code,unsigned(khz)};
                }
                left=remaining;
            }while(left);
            if(!get(io,d))return false;
        }
        return true;
    }
    template<class IO> bool get(IO &io,unsigned d){
        if(!call(io,8,1,d) || words!=1 || !cpu[d].frequency(rx[0]))return fail(8);
        cpu[d].current=rx[0];return true;
    }
    // Only raise an existing level. A changed readback belongs to firmware.
    template<class IO> bool update(IO &io,unsigned d,unsigned target){
        Domain &a=cpu[d];
        if(!target && !a.owned)return true;
        if(!get(io,d))return false;
        if(a.owned && a.current!=a.requested){a.owned=false;return true;}
        if(!a.owned)a.original=a.current;
        unsigned bound=target<a.cap?target:a.cap;
        unsigned low=0,high=~0u;
        if(a.limits){
            if(!call(io,6,1,d) || words<2)return fail(9);
            if(rx[0]!=~0u && !(high=a.frequency(rx[0])))return fail(10);
            if(rx[1] && !(low=a.frequency(rx[1])))return fail(11);
        }
        if(bound>high)bound=high;
        unsigned next=a.original,best=a.frequency(next);
        for(unsigned i=0;i<a.count;i++){
            auto p=a.table[i];
            if(p.khz>best && p.khz<=bound){best=p.khz;next=p.code;}
        }
        if(best<low || best>high || next==a.current)return true;
        if(!call(io,7,2,d,next))return false;
        ++changes;
        a.requested=next;
        a.owned=next!=a.original;
        io.delay(a.rate>200?a.rate:200);
        if(!get(io,d))return false;
        if(a.current!=next)a.owned=false;
        return true;
    }
    template<class IO> bool apply(IO &io,unsigned mode){
        for(unsigned d=0;d<2;d++){
            if(update(io,d,CanoeGovernor::khz(mode,d)))continue;
            // A matched SCMI status reply releases the channel. A timeout,
            // stale token or channel fault must never be followed by a send.
            if((error>>8)==3){
                unsigned reason=error;
                error=0;
                for(unsigned i=0;i<2;i++)if(cpu[i].owned && !update(io,i,0))break;
                if(!error)error=reason;
            }
            return false;
        }
        return true;
    }
};
}
