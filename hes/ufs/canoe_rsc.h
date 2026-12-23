#pragma once
#include "canoe_icc.h"
namespace hesufs {
// HES apps_rsc_drv2, active set 1. Only the pre-publication UFS bootstrap
// calls this, before the touch driver's TCS0 transactions can start.
struct CanoeRsc {
    static constexpr unsigned t=0xd00,stride=0x2a0,b=t+stride,bit=2,mask=0xfffffff;
    unsigned version=0,error=0,readMask=0,raised=0,confirmed=0,originalMc=0,finalMc=0;
    unsigned before=0,after=0,post=0,bit29=0;
    bool fail(unsigned code){error=code;return false;}
    template<class IO> bool transfer(IO &io,const CanoeIcc::Command *cmd,unsigned n,unsigned *reply){
        if(error || !n || n>7 || (reply && n!=1))return false;
        for(unsigned i=0;i<3;i++)
            if(!(io.rd(t+stride*i+0x28)&1) || io.rd(t+stride*i+0x2c))return fail(2);
        if((io.rd(t+4)&bit) || io.rd(b+0x20) || (io.rd(b+0x24)&0x1000000))return fail(3);
        unsigned saved=io.rd(t),ctrl=io.rd(b+0x24);
        if(saved==~0u)return fail(4);
        unsigned msg=reply?(version>=0x405?0x104u:0x108u):0x10108u;
        io.wr(b+0x24,0);
        for(unsigned i=0;i<n;i++){
            unsigned a=b+24*i;
            io.wr(a+0x34,msg);
            io.wr(a+0x38,cmd[i].address);
            if(!reply)io.wr(a+0x3c,cmd[i].data);
        }
        unsigned enabled=(1u<<n)-1;
        io.wr(t,saved|bit);
        // Completion comes from MSGID response requests. No inter-command dependency.
        io.wr(b+0x2c,enabled);
        io.wr(b+0x24,1u<<16);
        if(io.rd(b+0x24)!=(1u<<16) || io.rd(b+0x2c)!=enabled){
            io.wr(b+0x2c,0);io.wr(b+0x20,0);io.wr(b+0x24,ctrl);io.wr(t,saved);
            return fail(5);
        }
        io.wr(b+0x24,0x1010000);
        bool done=false;
        for(unsigned k=0;k<2000;k++){
            if((io.rd(t+4)&bit) && (io.rd(b+0x28)&1)){done=true;break;}
            io.delay();
        }
        if(!done){
            // Don't recycle a set that may still be executing.
            io.wr(t,saved);
            return fail(reply?6:7);
        }
        bool ok=true;
        for(unsigned i=0;i<n;i++){
            unsigned status=io.rd(b+24*i+0x40);
            if(status==~0u || !(status&(1u<<16)))ok=false;
        }
        if(reply)*reply=io.rd(b+0x44);
        io.wr(b+0x24,1u<<16);
        io.wr(b+0x24,0);
        io.wr(b+0x2c,0);io.wr(b+0x20,0);
        io.wr(t+8,bit);io.wr(t,saved);io.wr(b+0x24,ctrl);
        return ok || fail(8);
    }
    template<class IO> bool get(IO &io,unsigned addr,unsigned &v,unsigned checkBit=0){
        CanoeIcc::Command cmd{addr,0,0,0};
        if(!transfer(io,&cmd,1,&v))return false;
        if(v&0x90000000u)return fail(9);
        if(v&(1u<<29))bit29|=checkBit;
        v&=mask;
        return true;
    }
    template<class IO> bool boot(IO &io,const CanoeIcc &plan){
        if(version || error || !plan.planned)return false;
        version=(io.rd(0)>>8)&65535;
        if(version<0x300 || version>=0x500)return fail(1);
        unsigned floor[7]{};
        CanoeIcc::Command cmd[7]{};
        for(unsigned i=0;i<7;i++){
            if(!get(io,plan.res[i].address,floor[i]))return false;
            if(floor[i])before|=1u<<i;
            readMask|=1u<<i;
        }
        originalMc=floor[CanoeIcc::MC0];
        if(!plan.compose(floor,true,cmd))return fail(10);
        // Recheck under the same single-writer boot phase. Only send changed
        // resources, retaining the last-command commit for each VCD.
        unsigned n=0,changed=0;
        for(auto c:cmd){
            if((c.data&mask)==floor[c.index])continue;
            unsigned now;
            if(!get(io,c.address,now))return false;
            if(now!=floor[c.index])return fail(11);
            c.data|=1u<<30;
            if(n && cmd[n-1].group==c.group)cmd[n-1].data&=~(1u<<30);
            cmd[n++]=c;
            changed|=1u<<c.index;
        }
        if(n && !transfer(io,cmd,n,nullptr))return false;
        raised=changed;
        finalMc=originalMc;
        confirmed=readMask&~raised;
        for(unsigned i=0;i<n;i++){
            unsigned value;
            unsigned bit=1u<<cmd[i].index;
            if(!get(io,cmd[i].address,value,bit))return false;
            post|=bit;
            if(value)after|=bit;
            if(cmd[i].index==CanoeIcc::MC0)finalMc=value;
            if(value==(cmd[i].data&mask))confirmed|=1u<<cmd[i].index;
        }
        return confirmed==127 || fail(12);
    }
};
}
