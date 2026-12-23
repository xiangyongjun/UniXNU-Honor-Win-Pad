#include "native129.h"
#include <cassert>
#include <initializer_list>
struct Mock {
    uint32_t regs[256]={},buf[16384]={};
    unsigned error=0,writes=0,sends=0;
    Mock(){
        regs[0x30/4]=15;regs[0x34/4]=1;regs[0x60/4]=1;
        regs[0x50/4]=0xc2381000;regs[0x70/4]=0xc2382000;
    }
    uint32_t read(unsigned off){return regs[off/4];}
    void sync(){}
    void wait(){}
    void progress(const Report129 &){}
    bool route(){return error!=1;}
    uint32_t fault(){return sends&&error==3?0x402:0x400;}
    void write(unsigned off,uint32_t v){
        ++writes;
        assert(off==0x58||off==0x60||off==0x50);
        if(off==0x50)assert(!read(0x60)&&!read(0x58));
        if(error==2&&off==0x60)return;
        regs[off/4]=v;
        if(off!=0x58)return;
        assert(v==1 && read(0x60)==1 && read(0x50)==0xbf510000);
        assert(buf[4]==0xbf511000&&buf[6]==0x00800080&&!buf[7]);
        // Resolve the controller's advertised destination independently of run129.
        assert(buf[0]==0x11000000 && buf[2]==15 && !buf[5]);
        const unsigned start=buf[4]-read(0x50);
        const unsigned offset=(buf[6]>>16)*4, length=(buf[6]&65535)*4;
        assert(start>=1024 && start<sizeof(buf) && !(start&127));
        assert(offset>=32 && offset<=sizeof(buf)-start);
        assert(length>=(!sends?32u:287u) && length<=sizeof(buf)-start-offset);
        auto q=reinterpret_cast<uint8_t *>(buf)+start;
        auto p=q+offset;
        // Negative controls: reply in the wrong place, or leave the doorbell
        // pending even though a plausible reply and successful OCS are visible.
        if(error==16){regs[0x20/4]|=0x1000;++sends;return;}
        if(error==14) p=q+32;
        ++sends;
        if(error==15){buf[2]=0;p[0]=0x20;return;}
        if(error==4 || (error==9 && sends==2))return;
        regs[off/4]=0;
        buf[2]=error==5?1:0;
        if(sends==1){assert(!q[0]);p[0]=error==6?0:0x20;}
        else{
            assert(sends==2&&q[0]==0x16&&q[5]==1&&q[12]==1&&!q[13]&&q[19]==255);
            p[0]=0x36;p[12]=1;p[11]=p[19]=p[32]=64;p[33]=error==7?2:0;
            if(error==10)p[11]=255;
            p[48]=4;p[49]=0x10;p[56]=1;p[57]=2;
        }
    }
};
int main(){
    for(unsigned bit : {0x1000u,0x80u,0x400u}){
        Mock io;Report129 r={};
        io.regs[0x20/4]=bit;
        run129(io,io.buf,0xbf510000,0xc2381000,0xc2382000,r);
        if(bit==0x400)assert(r.nop==8 && r.query==8);
        else assert(r.nop==1 && r.is==bit && !io.writes);
    }
    {
        Mock io;Report129 r={};io.error=16;
        io.regs[0x20/4]=0x400;
        run129(io,io.buf,0xbf510000,0xc2381000,0xc2382000,r);
        assert(r.nop==3 && r.is==0x1400 && r.door==1 && r.restore==1);
        assert(!r.query && io.sends==1 && io.read(0x50)==0xbf510000);
    }
    for(unsigned e=14;e<=15;e++){
        Mock io;io.error=e;Report129 r={};
        run129(io,io.buf,0xbf510000,0xc2381000,0xc2382000,r);
        assert(io.sends==1 && !r.query);
        if(e==14)assert(r.nop==6 && !r.door && r.restore==8);
        else assert(r.nop==4 && r.door==1 && r.restore==1 && !r.header);
    }
    for(unsigned e=8;e<=13;e++){
        Mock io;io.error=e;Report129 r={};
        if(e==8)io.regs[0x58/4]=2;
        if(e==11)io.regs[0x80/4]=1;
        if(e==12)io.regs[0x50/4]+=1024;
        if(e==13)io.regs[0x20/4]=0x800;
        run129(io,io.buf,0xbf510000,0xc2381000,0xc2382000,r);
        if(e==9)assert(r.nop==8&&r.query==4&&r.restore==1&&io.sends==2);
        else if(e==10)assert(r.nop==8&&r.query==7&&r.restore==8);
        else assert(io.writes==0 && r.nop==1);
    }
    for(unsigned e=0;e<8;e++){
        Mock io;io.error=e;Report129 r={};
        run129(io,io.buf,0xbf510000,0xc2381000,0xc2382000,r);
        if(!e)assert(r.nop==8&&r.query==8&&r.device==0x04100102);
        else if(e==7)assert(r.query==7);
        else assert(r.nop==e&&!r.query);
        if(e==1)assert(!io.writes);
        if(e==4)assert(io.sends==1&&r.restore==1&&io.read(0x58)==1);
        if(!e || e>=5)assert(r.restore==8&&io.read(0x50)==0xc2381000);
    }
}
