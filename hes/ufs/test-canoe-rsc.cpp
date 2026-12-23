#include "canoe_rsc.h"
#include <cassert>
#include <cstdio>
using namespace hesufs;
struct Controller {
    using R=CanoeRsc;
    unsigned regs[0x2000/4]{},floor[7]{5000,0,2,1u<<14,1,0,8};
    unsigned writes=0,readCount=0,mode=0;
    Controller(){
        regs[0]=0x40500;
        regs[R::t/4]=5;
        for(unsigned i=0;i<3;i++)regs[(R::t+R::stride*i+0x28)/4]=1;
    }
    unsigned rd(unsigned a){assert(a<sizeof regs && !(a%4));return regs[a/4];}
    void delay(){}
    void wr(unsigned a,unsigned v){
        constexpr auto t=R::t,b=R::b;
        assert(a==t || a==t+8 || (a>=b && a<b+R::stride));
        if(a==t+8){assert(v==2);regs[(t+4)/4]&=~v;return;}
        regs[a/4]=v;
        if(a!=b+0x24 || v!=0x1010000)return;
        assert(rd(t)==7 && !rd(b+0x20));
        unsigned flags=rd(b+0x2c);
        assert(flags && flags<128 && !(flags&(flags+1)));
        if(mode==1)return;
        regs[(t+4)/4]|=2;
        for(unsigned i=0;flags;flags>>=1,i++){
            unsigned x=b+24*i,addr=rd(x+0x38);
            unsigned k=(addr-0x50000)/4;
            assert(k<7);
            regs[(x+0x40)/4]=mode==2?0:0x10000;
            if(rd(x+0x34)==0x10108){
                ++writes;
                unsigned value=rd(x+0x3c);
                assert(value&(1u<<29));
                if(flags>1){
                    unsigned next=(rd(x+24+0x38)-0x50000)/4;
                    assert(next/2>=k/2);
                    assert(bool(value&(1u<<30))==(k/2!=next/2));
                }else assert(value&(1u<<30));
                if(mode!=4)floor[k]=value&R::mask;
            }else{
                assert(i==0 && flags==1 && rd(x+0x34)==(regs[0]>=0x40500?0x104u:0x108u));
                ++readCount;
                regs[(x+0x44)/4]=mode==3 && readCount==8?1:mode==5?~0u:floor[k];
                if(mode==9)regs[(x+0x44)/4]=0;
                if(mode==7)regs[(x+0x44)/4]|=1u<<29;
            }
        }
    }
};
int main(){
    CanoeIcc p;
    for(unsigned i=0;i<7;i++)p.res[i]={0x50000+4*i,1000000,8,i/2};
    p.found=127;
    assert(p.plan(0x05050202));
    for(unsigned mode=0;mode<10;mode++){
        Controller io;
        io.mode=mode;
        if(mode==6)io.regs[(CanoeRsc::t+0x2c)/4]=1;
        if(mode==7)io.regs[0]=0x30400;
        if(mode==8)io.regs[0]=0;
        if(mode==9)io.regs[0]=0x40300;
        CanoeRsc r;
        bool ok=r.boot(io,p);
        assert(io.rd(CanoeRsc::t)==5);
        if(mode==0 || mode==7){
            assert(ok && r.confirmed==127 && r.raised==126 && io.writes==6);
            assert(r.before==0x5d && r.post==126 && r.after==126 && r.bit29==(mode==7?126u:0u));
            assert(io.floor[0]==5000 && io.floor[2]==3 && io.floor[3]==(1u<<14)+2918);
            assert(r.finalMc==11673 && io.floor[4]==3 && io.floor[6]==9);
            CanoeRsc again;
            assert(again.boot(io,p) && !again.raised && io.writes==6);
        }else{
            assert(!ok && r.error);
            if(mode==9){
                assert(r.error==12 && r.raised==127 && r.post==127 && !r.confirmed);
                assert(!r.before && !r.after && !r.bit29 && io.readCount==21 && io.writes==7);
                assert(!r.boot(io,p) && io.writes==7);
            }else if(mode==4)assert(r.error==12 && r.confirmed==1);
            else assert(!io.writes);
        }
    }
    puts("RSC DRV2: both read formats, preservation, VCD, no-op, busy, timeout, changed floor and readback OK");
}
