#include "canoe_its.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using hesufs::CanoeIts;
struct ItsMock {
    uint64_t regs[3][64]{},pa=0xbe000000,redist[2]{0x17180000,0x171c0000};
    uint64_t data[CanoeIts::bytes/8]{};
    unsigned fault=0,writes=0,pauses=0;
    unsigned typer=(15u<<19)|(1u<<17),blocked=0,uncached=0;
    bool cleaned=false,noShare=false,ignoreNC=false;
    unsigned distributorType(){return typer;}
    ItsMock(unsigned f,bool pta):fault(f){
        regs[0][0]=0x80000000u|(f==1);
        regs[0][1]=1|(7<<13)|(pta?1<<19:0);
        regs[0][32]=1ull<<56;
        regs[0][33]=4ull<<56;
        if(f==2)regs[0][33]|=CanoeIts::valid;
        if(f==3)regs[0][16]=CanoeIts::valid;
        for(unsigned q=0;q<2;q++)regs[q+1][1]=(uint64_t(4+q)<<40)|((7+q)<<8)|1;
        if(f==4)regs[1][0]=1;
        if(f==5)pa+=4096;
    }
    bool frames(){return fault!=6;}
    bool allocate(){return fault!=7;}
    void clean(){cleaned=true;}
    void pause(){++pauses;}
    unsigned get32(unsigned r,unsigned a){return get(r,a);}
    uint64_t get(unsigned r,unsigned a){
        assert(r<3 && a<512 && !(a&3));return regs[r][a/8]>>((a&4)*8);
    }
    void put32(unsigned r,unsigned a,unsigned v){put(r,a,v);}
    void put(unsigned r,unsigned a,uint64_t v){
        assert(cleaned);++writes;
        if(fault==8 && a==0x100)return;
        if(fault==9 && r && a==0x78)return;
        if(r && !a){
            for(unsigned cpu=1;cpu<=2;cpu++)assert(regs[cpu][14] && regs[cpu][15]);
            if(blocked==3*r)return;
        }
        if(r && (a==0x70 || a==0x78)){
            if(blocked==3*(r-1)+1+(a==0x78))v^=1ull<<50;
            if(noShare){
                if(!(v&0xc00)){
                    if(ignoreNC)return;
                    ++uncached;
                }
                v&=~0xc00ull;
            }
        }
        if(!r && (a==0x100 || a==0x108) && fault>=13)
            v=(v&~0x300ull)|((fault==13?1ull:fault==14?0ull:3ull)<<8);
        regs[r][a/8]=v;
        if(r || a!=0x88 || !v)return;
        assert(v==15*32 && (regs[0][0]&1) && (regs[1][0]&1) && (regs[2][0]&1));
        auto p=data+16384;
        for(unsigned q=0;q<2;q++){
            auto target=(regs[0][1]&(1<<19))?redist[q]:uint64_t(7+q)<<16;
            assert(p[8*q]==9 && p[8*q+2]==(CanoeIts::valid|target|q));
            assert(p[8*q+4]==5 && p[8*q+6]==target);
            auto e=p+20+q*20;
            assert(e[0]==0x600000000a && e[1]==((uint64_t(8192+q)<<32)|q) && e[2]==q);
            assert(e[4]==0x600000000c && e[5]==q && e[8]==5 && e[10]==target);
            assert(e[12]==0x6000000003 && e[13]==q && e[16]==5 && e[18]==target);
        }
        assert(p[16]==0x6000000008 && p[17]==0 && p[18]==(CanoeIts::valid|(pa+196608)));
        assert(data[32768]==0xa3a3);
        regs[0][18]=fault==10?1:fault==11?0:v;
    }
    bool delivered(){return fault!=12;}
};
struct CtlMock:ItsMock {
    unsigned cpu,mode,reads=0,enables=0;
    CtlMock(unsigned r,unsigned m):ItsMock(0,true),cpu(r),mode(m){}
    unsigned get32(unsigned r,unsigned a){
        if(r==cpu && !a && regs[2][15]){
            ++reads;
            if(mode==1)return 1;                       // Another owner.
            if(mode==2)return 8;                       // Busy before write.
            if(mode==3 && reads<=3)return 8;           // Busy then clears.
            if(mode==4 && enables)return 9;            // RWP after enable.
            if(mode==5 && enables)return 0;            // No readback.
            if(mode==6 && enables && reads<5)return 9; // Delayed acceptance.
            if(mode==7)return reads==1?8:1;
            if(mode==8 && reads<=1000)return 8;       // No budget to verify.
        }
        return ItsMock::get32(r,a);
    }
    void put32(unsigned r,unsigned a,unsigned v){
        if(r==cpu && !a)assert(++enables==1 && v==1);
        ItsMock::put32(r,a,v);
    }
};
int main(){
    for(unsigned cpu:{1,2})for(unsigned mode=1;mode<=8;mode++){
        CtlMock b(cpu,mode);CanoeIts its;
        bool ok=its.setup(b);
        assert(ok==(mode==3 || mode==6));
        if(ok){assert(!its.ctlTrace && b.enables==1 && b.pauses==3);continue;}
        assert(its.stage==5 && its.detail==cpu*3 && !b.regs[0][17]);
        unsigned trace=its.ctlTrace;
        assert((trace>>17)==0xd && ((trace>>16)&1)==b.enables);
        assert(b.enables==unsigned(mode==4 || mode==5));
        assert((trace&1023)==(mode==1?0:mode==7?1:1000));
        assert(((trace>>14)&3)==(mode==1?1:b.enables?0:2));
        assert(((trace>>12)&3)==(mode==4?3:mode==2?2:mode==1 || mode==7?1:0));
        if(mode==7)assert(((trace>>10)&3)==3);
    }
    for(bool pta:{true,false})for(unsigned f=0;f<=12;f++){
        ItsMock b(f,pta);CanoeIts its;
        assert(its.setup(b)==(f==0));
        if(f && f<8)assert(!b.writes);
        if(f>=11)assert(b.pauses==2000);
        if(f>=10)assert(its.stage==6 && its.detail==f-8);
        if(!f)assert(its.stage==7);
    }
    for(unsigned f=13;f<=15;f++){
        ItsMock b(f,true);CanoeIts its;
        assert(its.setup(b)==(f!=15));
        if(f==15){assert(its.stage==4 && its.detail==1);continue;}
        for(unsigned i=32;i<34;i++)assert((b.regs[0][i]&1023)==(f==13?0x103:15));
    }
    for(unsigned i=1;i<=6;i++){
        ItsMock b(0,true);CanoeIts its;
        b.blocked=i;
        assert(!its.setup(b) && its.stage==5 && its.detail==i && !b.regs[0][17]);
        if(i%3)assert(!b.regs[1][0] && !b.regs[2][0]);
    }
    for(unsigned bad:{~0u,15u<<19,(12u<<19)|(1u<<17)}){
        ItsMock b(0,true);CanoeIts its;
        b.typer=bad;
        assert(!its.setup(b) && its.stage==2 && !b.writes);
    }
    for(unsigned bits:{14,15,16,20}){
        ItsMock b(0,true);CanoeIts its;
        b.typer=((bits-1)<<19)|(1u<<17);b.noShare=true;
        assert(its.setup(b) && b.uncached==4);
        for(unsigned r=1;r<=2;r++)assert((b.regs[r][14]&31)==(bits>16?15:bits-1));
    }
    {
        ItsMock b(0,true);CanoeIts its;
        b.noShare=b.ignoreNC=true;
        assert(!its.setup(b) && its.stage==5 && its.detail==1 && !b.regs[1][0]);
    }
    puts("ITS target formats, LPI width, non-shareable tables, both redistributors and IRQ timeout OK");
}
