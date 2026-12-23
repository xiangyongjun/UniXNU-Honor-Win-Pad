#include "stock243.h"
#include <cassert>
#include <cstdio>
#include <cstring>
using S=hesusb::Stock243;
struct Board {
    uint32_t d[1024]{},q[1024]{},link[8]{},ref[24]{},gcc[38]{},aux[7]{},
             m31[128]{},eud[1]{},pcs[1024]{},combo[8]{};
    unsigned delays=0,mode=0;
    static inline Board *active;
    static void fence(){
        auto &b=*active;
        if(b.mode==4 && (b.d[68]&1))b.d[68]&=~1u;
        if(b.mode==5 && (b.d[68]&1))b.q[0x810/4]^=8;
        if(b.mode==6 && (b.q[0x810/4]&0x100000))b.q[0x810/4]&=~0x100000;
        if(b.mode==7 && b.d[64]==14)b.d[64]=0;
        // Simulate a controller window unavailable throughout CLK_DIS.
        if(b.mode==8)b.d[72]=(b.q[0x808/4]&256)?~0u:0x33313130;
    }
    static void stall(unsigned us){
        auto &b=*active;
        if(us==1500){assert(b.ref[23]&1);return;}
        assert(us==100 && b.delays<2);
        assert(b.q[0x808/4]==(b.delays?0x4109u:0x4300u));
        if(b.mode==1)b.q[0x808/4]^=0x4000;
        if(b.mode==2)b.gcc[28]=1;
        if(b.mode==3)b.d[449]=1u<<31;
        ++b.delays;
    }
    S board;
    explicit Board(bool ss=false):board{d,q,link,ref,m31,eud,{gcc,aux,q,pcs,combo},ss,fence,stall}{
        active=this;
        gcc[1]=0xfa22f800;aux[6]=0xfa222800;
        gcc[6]=gcc[36]=gcc[37]=0x08000001;
        gcc[10]=gcc[11]=gcc[26]=gcc[27]=1;gcc[28]=ss?1:0x80000001;
        d[68]=0x102004;d[72]=0x33313130;d[80]=0x4020400a;d[83]=2;
        d[451]=0x420004;d[448]=0x80000005;d[176]=0x40001;
        d[71]=0x2060000;d[65]=0x48ad;link[4]=0x74a2ad88;
        q[0x810/4]=0x10000042;q[0x808/4]=0x4200;q[0x828/4]=0x400;
        q[0x830/4]=ss?1u<<24:0;
        ref[21]=0x12345678;ref[19]=0x20;ref[23]=0x24;
        combo[0]=1;combo[1]=!ss;combo[2]=ss;
        pcs[0xe00/4]=!ss;pcs[0xe14/4]=ss?0:64;
        pcs[0xe40/4]=ss;pcs[0xe44/4]=ss?3:0;
        m31[0x54/4]=0x6b;m31[0x3c/4]=1;m31[0x64/4]=7;m31[0xb8/4]=1;
    }
    void clean(){
        assert(!d[256] && !d[257] && !d[258] && !d[259]);
        assert(!d[450] && !d[456] && !d[515] && !d[519]);
        assert(ref[21]==0x12345678 && !eud[0]);
    }
};
int main(int argc,char **argv){
    if(argc==2 && !std::strcmp(argv[1],"--sequence")){
        auto emit=[](const char *name,const auto &list){
            for(auto c:list)std::printf("%s %x %x %x\n",name,c.offset,c.mask,c.bits);
        };
        emit("hs",S::highSpeed);emit("ss",S::superSpeed);emit("common",S::common);
        emit("post",S::afterReset);return 0;
    }
    for(unsigned mode=0;mode<4;++mode){
        bool ss=mode&1;
        Board b(ss);
        if(mode&2)b.ref[23]|=1;
        if(mode==3)b.ref[19]|=1;
        assert(b.board.start(11) && !b.board.fault && b.delays==(ss?0:2));
        assert(b.board.sample(false)==(ss?0xfffu:0xbffu));
        assert(b.q[0x808/4]==(ss?0x4200u:0x4009u) && b.q[0x828/4]==0x402);
        assert(b.q[0x810/4]==0x10100042 && b.q[0x830/4]==(ss?0x1000000u:0u));
        assert(b.d[448]==(ss?0x80000005u:0x80000000u));
        assert(b.d[176]==(ss?0x8000401u:0x8040401u) && b.d[68]==0x102005);
        assert(b.d[71]==0x83660000 && b.link[4]==0x7406ad05);
        assert(!b.d[449] && b.d[128]==256 && !b.d[64] && b.d[65]==0x48ad);
        assert(b.ref[23]==0x25 && b.ref[19]==0x21u);
        b.clean();
        b.d[449]=1u<<30;
        assert(b.board.sample(false)==(ss?0xfffu:0xbffu));
        b.d[449]=0;
        if(mode&2)b.d[128]|=64;
        assert(b.board.finishReset() && b.board.sample(true)==(ss?0xfffu:0xbffu));
        assert(b.d[449]==0x10f00000 && b.d[64]==14 && b.d[65]==0x4ead);
        assert(b.d[68]==0x102005 && b.d[128]==0 && !(b.d[176]&1));
        assert(b.d[448]==(ss?0x80400005u:0x80400000u));
        b.clean();
    }
    for(unsigned fault=0;fault<=23;fault++){
        Board b;
        unsigned rep=11;
        switch(fault){
            case 0:b.board.ref=nullptr;break;
            case 1:b.eud[0]=1;break;
            case 2:b.gcc[1]=0;break;
            case 3:b.aux[6]=0;break;
            case 4:b.d[449]=1u<<30;break;
            case 5:b.d[456]=1;break;
            case 6:b.d[256]=4096;break;
            case 7:b.d[451]=0;break;
            case 8:b.d[515]=0x400;break;
            case 9:b.combo[0]|=2;break;
            case 10:b.combo[7]=1;break;
            case 11:b.pcs[0xe44/4]=3;break;
            case 12:rep=10;break;
            case 13:b.m31[0x50/4]=2;break;
            case 14:b.link[4]=~0u;break;
            case 15:b.ref[23]=~0u;break;
            case 16:b.q[0x830/4]=1u<<24;break;
            case 17:b.d[128]=64;break;
            case 18:b.d[176]=1u<<17;break;
            case 19:b.d[72]=0;break;
            case 20:b.d[80]=0;break;
            case 21:b.q[0x808/4]|=1;break;
            case 22:b.board.link=nullptr;break;
            case 23:b.d[450]=1;break;
        }
        Board saved=b;
        assert(!b.board.start(rep) && b.board.fault>>24==0xc0);
        assert(!std::memcmp(b.d,saved.d,sizeof(b.d)) && !std::memcmp(b.q,saved.q,sizeof(b.q)));
        assert(!std::memcmp(b.ref,saved.ref,sizeof(b.ref)) && !std::memcmp(b.link,saved.link,sizeof(b.link)));
    }
    for(unsigned fault=1;fault<=6;++fault){
        Board b;b.mode=fault;
        assert(!b.board.start(11) && b.board.fault && (b.d[449]==0)==(fault!=3));
        if(fault<4)assert(b.delays==(fault==3?2:1) && b.d[68]==0x102004);
        b.clean();
    }
    {
        Board b;b.mode=8;
        assert(b.board.start(11) && b.delays==2 && b.board.finishReset());
    }
    for(unsigned fault=0;fault<6;++fault){
        Board b;assert(b.board.start(11));
        if(!fault)b.d[449]=1u<<30;
        if(fault==1)b.d[449]=1u<<31;
        if(fault==2)b.d[456]=1;
        if(fault==3)b.d[258]=0x1000;
        if(fault==4)b.d[451]=0;
        if(fault==5)b.mode=7;
        assert(!b.board.finishReset() && b.board.fault);
        assert(!b.d[64] && b.d[65]==0x48ad && b.d[128]==256);
    }
    return 0;
}
