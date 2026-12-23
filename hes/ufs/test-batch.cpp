#include "batch.h"
#include <cassert>
using namespace hesufs;
constexpr unsigned base=0xbf510000,tr=0xc2380000,tm=tr+4096;
struct Mock {
    alignas(4096) uint32_t w[1024]{};
    uint32_t regs[256]{};
    unsigned fault,commands=0,uic=0,writes=0,waits=0;
    explicit Mock(unsigned f):fault(f){
        regs[0x20/4]=0x400;regs[0x30/4]=0x10f;regs[0x34/4]=1;
        regs[0x50/4]=tr;regs[0x60/4]=1;regs[0x70/4]=tm;
        if(f==1)regs[0x64/4]=1;
        if(f==2)regs[0x58/4]=1;
        if(f==3)regs[0x24/4]=1;
    }
    bool held(){return fault!=4 && !(fault==14 && commands);}
    unsigned read(unsigned o){return regs[o/4];}
    void shortWait(){}
    void wait(){assert(++waits<=1500);}
    void progress(const BatchReport &){}
    void sync(){}
    void write(unsigned o,unsigned v){
        ++writes;
        auto &reg=regs[o/4];
        if(o==0x20 || o==0x64){
            assert(v==1 || (o==0x20 && (v==0x400 || (v==0x20 && uic==3))));
            if(fault!=5)reg&=~v;
            return;
        }
        if(o==0x60){assert(v<=1 && !read(0x58));if(fault!=9)reg=v;return;}
        if(o==0x50){assert(!read(0x60) && (v==base || v==tr));reg=v;return;}
        if(o==0x94 || o==0x98 || o==0x9c){reg=v;return;}
        if(o==0x90){
            assert(!read(0x20) && uic<4);
            unsigned step=uic++;
            if(step==1 || step==3){
                assert(v==1 && read(0x94)==0x410000);
                regs[8]=0x400;regs[0x9c/4]=step==1?1:2;return;
            }
            if(step==2){
                assert(v==0x18 && !read(0x94) && !read(0x98) && !read(0x9c));
                regs[8]=0x420;return;
            }
            assert(v==1 && read(0x94)==0x15610000);
            if(fault!=6)regs[8]=0x400;
            regs[0x98/4]=fault==7;regs[0x9c/4]=fault==8?0:2;return;
        }
        assert(o==0x58 && v==1 && !reg && commands<19 && read(0x50)==base && read(0x60)==1);
        bool query=commands++!=0,power=commands==2,flag=power || commands==3 || w[4]==base+3072;
        assert(w[0]==0x21000000 && w[2]==15 && w[4]==base+(flag?3072:query?2048:1024));
        assert(w[6]==(flag?0x80008u:query?0x8000fu:0x80008u) && w[7]==(flag?0x100000u:query?0x180000u:0x100000u));
        auto q=reinterpret_cast<uint8_t *>(w+(flag?768:query?512:256));
        for(unsigned i=0;i<32;i++){
            unsigned expected=i==0?0x16:i==5?1:i==12?(power?3:flag?5:1):i==13?(power?2:unsigned(flag)):i==19&&!flag?28:0;
            assert(q[i]==(query?expected:0));
        }
        if(fault==10 || (fault==15 && query)){reg=1;return;}
        w[2]=fault==11;
        regs[8]=fault==17?0x405:0x401;
        regs[0x64/4]=fault!=13;
        auto p=q+32;p[0]=query?0x36:0x20;p[3]=fault==12?9:0;
        if(flag){p[5]=1;p[12]=power?3:5;p[13]=power?2:1;p[23]=power?0x11:0;}else if(query){
            p[5]=1;p[12]=1;p[11]=p[19]=p[32]=fault==16?25:28;
            p[48]=3;p[49]=0x10;p[56]=1;p[57]=2;
        }
    }
};
struct DepthMock:Mock {
    unsigned shared,lu;
    DepthMock(unsigned d,unsigned u):Mock(0),shared(d),lu(u){}
    void write(unsigned o,unsigned v){
        if(o!=0x58 || commands<3){Mock::write(o,v);return;}
        auto q=reinterpret_cast<unsigned char *>(w+512),p=q+32;
        bool unit=commands==4;
        assert(commands<5 && q[0]==0x16 && q[12]==1 && q[13]==(unit?2:0) && !q[14]);
        assert(q[19]==(unit?28:36) && w[6]==(unit?0x8000fu:0x80011u));
        ++commands;w[2]=0;regs[8]=0x401;regs[25]=1;
        p[0]=0x36;p[5]=1;p[12]=1;p[13]=p[33]=q[13];
        p[11]=p[19]=q[19];p[32]=unit?45:89;
        if(unit){p[35]=1;p[38]=lu;}
        else{p[48]=4;p[49]=16;p[65]=shared;}
    }
};
struct RestoreMock:Mock {
    unsigned scenario;
    explicit RestoreMock(unsigned n):Mock(0),scenario(n){}
    void write(unsigned o,unsigned v){
        if(commands==4){
            if(scenario==0 && o==0x60 && !v)return;
            if(scenario==1 && o==0x50 && v==tr)return;
            if(scenario==2 && o==0x60 && v)return;
            if(scenario==3 && o==0x64)return;
        }
        Mock::write(o,v);
        if(o==0x58 && commands==4){
            auto p=reinterpret_cast<uint8_t *>(w+520);
            if(scenario==4)p[3]=1;
            if(scenario==5)p[19]=63;
            if(scenario==6)p[33]=1;
            if(scenario==7)regs[0x78/4]=1;
            if(scenario==8)regs[0x64/4]=3;
            if(scenario==9)regs[0x20/4]=0x400;
        }
    }
};
struct QueryMock:Mock {
    unsigned mode;
    explicit QueryMock(unsigned n):Mock(0),mode(n){}
    void write(unsigned o,unsigned v){
        Mock::write(o,v);
        if(o!=0x58 || commands!=4)return;
        auto p=reinterpret_cast<uint8_t *>(w+520);
        constexpr unsigned fields[]={6,7,8,10};
        if(mode<4)p[fields[mode]]=0xfa;
        if(mode==4)p[32]=0x59;
        if(mode==5)p[11]=p[19]=p[32]=29;
        if(mode==6)p[32]=27;
        if(mode==7)p[11]=p[19]=26;
        if(mode==8)p[11]=p[19]=p[32]=26;
        if(mode==9)p[18]=1;
    }
};
struct FlagMock:Mock {
    unsigned mode;
    explicit FlagMock(unsigned n):Mock(0),mode(n){}
    void write(unsigned o,unsigned v){
        Mock::write(o,v);
        if(o!=0x58)return;
        if(commands==4 && mode==10)reinterpret_cast<uint8_t *>(w+520)[6]=255;
        if(commands<3)return;
        auto p=reinterpret_cast<uint8_t *>(w+776);
        if(mode==1)p[23]=1;
        if(mode==2)p[6]=255;
        if(mode==3)p[23]=2;
        if(mode==4)p[13]=0;
        if(mode==5)p[3]=1;
        if(mode==6)p[22]=1;
        if(mode==7)p[11]=1;
        if(mode==8)p[12]=1;
        if(mode==9)p[5]=0;
    }
};
struct RawMock:Mock {
    unsigned mask;
    explicit RawMock(unsigned n):Mock(0),mask(n){}
    void write(unsigned o,unsigned v){
        Mock::write(o,v);
        if(o!=0x58 || commands!=2)return;
        auto p=reinterpret_cast<uint8_t *>(w+776);
        constexpr unsigned field[]={5,12,13,14,15,11,18,19,20,21,22,23};
        for(unsigned i=0;i<12;i++)if(mask&(1u<<i))p[field[i]]=0xa0+i;
        p[31]=0xfe;
    }
};
struct PowerMock:Mock {
    unsigned mode,reads=0;
    explicit PowerMock(unsigned n):Mock(0),mode(n){}
    void write(unsigned o,unsigned v){
        Mock::write(o,v);
        if(o!=0x58 || w[4]!=base+3072)return;
        auto q=reinterpret_cast<uint8_t *>(w+768);
        auto p=q+32;
        if(q[12]==3){
            assert(++reads==1);
            if(mode==0)p[6]=255;
            if(mode==1)p[5]=0;
            if(mode==2)p[13]=1;
            if(mode==3)p[12]=5;
            if(mode==4)p[23]=0x11;
            if(mode>=7 && mode<=11)p[23]=mode<=9?(mode-7)*0x10+0x10:mode-5;
            if(mode==12)p[23]=1;
            if(mode==13)p[20]=1;
        }else if((mode==5 || mode==6) && commands<18)p[23]=1;
    }
    void wait(){Mock::wait();if(mode==6)regs[0x78/4]=1;}
};
struct StartMock:Mock {
    unsigned mode,starts=0,reads=0;
    explicit StartMock(unsigned n):Mock(0),mode(n){}
    void write(unsigned o,unsigned v){
        if(o==0x58 && w[4]==base+1536){
            assert(++starts==1 && reads==1 && commands==2 && v==1);
            assert(w[0]==0x01000000 && w[2]==15 && w[6]==0x80010 && w[7]==0x180000);
            auto q=reinterpret_cast<uint8_t *>(w+384);
            for(unsigned i=0;i<32;i++)
                assert(q[i]==(i==0?1:i==2?0xd0:i==16?0x1b:i==20?0x10:0));
            if(mode==5){regs[0x58/4]=1;return;}
            w[2]=mode==6;regs[8]=0x401;regs[0x64/4]=1;
            auto p=q+32;p[0]=0x21;p[2]=mode==4?0:0xd0;
            if(mode==3){p[7]=2;p[11]=20;p[33]=18;p[34]=0x70;p[36]=6;p[46]=0x29;}
            return;
        }
        if(o==0x58 && w[4]==base+3072 && reinterpret_cast<uint8_t *>(w+768)[12]==3){
            commands=1;
            Mock::write(o,v);
            ++reads;
            auto p=reinterpret_cast<uint8_t *>(w+776);
            if(reads==1 || mode==1)p[23]=0x33;
            else if(mode==2 || (mode==7 && reads==2))p[23]=0x10;
            else if(mode==8)p[23]=0x22;
            else if(mode==9)p[23]=0x44;
            return;
        }
        Mock::write(o,v);
    }
};
struct LinkMock:Mock {
    unsigned mode;
    explicit LinkMock(unsigned n):Mock(0),mode(n){}
    void wait(){
        Mock::wait();
        if(uic==3 && mode==13 && waits==149)regs[8]=0x420;
        if(uic==3 && mode==14 && waits==1)regs[8]=0x400;
        if(uic==3 && mode==14 && waits==2)regs[8]=0x420;
    }
    void write(unsigned o,unsigned v){
        Mock::write(o,v);
        if(o!=0x90)return;
        if(uic==2){
            if(mode==0)regs[8]=0;
            if(mode==1)regs[39]=2;
            if(mode==2)regs[39]=0x101;
            if(mode==3)regs[38]=1;
        }
        if(uic==3){
            if(mode==4)regs[8]=0x20;
            if(mode==5 || mode==13)regs[8]=0x400;
            if(mode==14)regs[8]=0;
            if(mode==6)regs[38]=1;
            if(mode==7)regs[12]=0x70f;
            if(mode==8)regs[8]=0x424;
        }
        if(uic==4){
            if(mode==9)regs[8]=0;
            if(mode==10)regs[39]=1;
            if(mode==11)regs[39]=0;
            if(mode==12)regs[39]=~0u;
        }
    }
};
int main(){
    for(unsigned d=0;d<=65;d++)for(unsigned u=0;u<=65;u++){
        DepthMock io(d,u);BatchReport r{};
        batch(io,io.w,base,tr,tm,r,false,false,0,1,false,true);
        unsigned n=64;
        if(d && d<n)n=d;
        if(u && u<n)n=u;
        assert(!r.error && io.commands==5 && r.deviceDepth==d && r.unitDepth==u &&
               r.queueDepth()==(!u && !d?2:n));
    }
    for(unsigned n=0;n<10;n++){
        StartMock m(n);BatchReport r{};
        batch(m,m.w,base,tr,tm,r);
        assert(m.starts==1 && r.initialPower==0x33);
        constexpr unsigned errors[]={0,0x38,0x38,0x39,0x39,19,13,0,0x38,0x35};
        assert(r.error==errors[n]);
        if(n==0 || n==7)assert(r.stage==8 && r.restored && r.device && r.power==0x11 && m.reads==(n?3u:2u));
        else assert(!r.polls && !r.device);
        if(n==2)assert(m.reads==11 && m.waits==180);
        if(n==3)assert(r.sense==0x70062900 && r.reply==2);
        if(n>=3 && n<=6)assert(r.stage==12 && m.reads==1 && !r.restored);
        batch(m,m.w,base,tr,tm,r);
        assert(m.starts==1);
    }
    for(unsigned n=1;n<4096;n++){
        RawMock m(n);BatchReport r{};
        batch(m,m.w,base,tr,tm,r);
        assert(r.stage==11 && r.error==0x35 && r.mismatch==n);
        assert(m.commands==2 && !r.power && !r.polls && !r.restored);
        auto p=reinterpret_cast<uint8_t *>(m.w+776);
        for(unsigned j=0;j<32;j++)
            assert(((r.raw[j/4]>>(24-8*(j%4)))&255)==p[j]);
    }
    for(unsigned n=0;n<=10;n++){
        FlagMock m(n);BatchReport r{};
        batch(m,m.w,base,tr,tm,r);
        assert(m.commands==((!n || n==10)?4u:n==1?18u:3u));
        assert(r.stage==(!n?8u:n==10?5u:9u));
        assert(r.error==(!n?0u:n==1?0x36u:n==2||n==5||n==10?14u:0x35u));
        assert(r.initFlag==(!n||n==10?0u:n==1?1u:~0u));
        assert(r.restored==unsigned(n<=1) && m.read(0x50)==(n<=1?tr:base));
        if(n==2 || n==10)assert(r.reply==0xff000000 && !r.device);
        auto writes=m.writes;
        batch(m,m.w,base,tr,tm,r);
        assert(m.writes==writes);
    }
    for(unsigned n=7;n<=13;n++){
        PowerMock m(n);BatchReport r{};
        batch(m,m.w,base,tr,tm,r);
        assert(r.stage==11 && !r.device && m.reads==1);
        if(n<=9){
            assert(r.power==(n-7)*0x10+0x10 && r.error==0x38 && r.restored && m.commands==2);
            assert(r.initFlag==~0u && !r.polls && m.read(0x50)==tr);
        }else assert(!r.power && r.error==0x35 && m.commands==2 && !r.polls);
    }
    for(unsigned n=0;n<=6;n++){
        PowerMock m(n);BatchReport r{};
        batch(m,m.w,base,tr,tm,r);
        assert(m.reads==1);
        if(n<4)assert(m.commands==2 && r.stage==11 && r.error==(n?0x35u:14u));
        if(n==4)assert(m.commands==4 && r.polls==1 && r.stage==8 && !r.error);
        if(n==5)assert(m.commands==19 && r.polls==16 && r.stage==8 && m.waits==1500 && !r.error);
        if(n==6)assert(m.commands==3 && r.error==0x37 && !r.restored);
        batch(m,m.w,base,tr,tm,r);
        assert(m.reads==1);
    }
    for(unsigned n=0;n<10;n++){
        QueryMock m(n);BatchReport r{};
        batch(m,m.w,base,tr,tm,r);
        bool success=n==4 || n==8;
        assert(r.reply==(n<4?0xfau<<(24-8*n):0u));
        assert(r.error==(success?0u:n<4?14u:16u));
        assert(m.commands==4 && r.restored==unsigned(success));
        assert(r.device==(success?0x03100102u:0u));
        if(n==4)assert(r.lengths==0x1c1c5900);
        if(n<4)assert(r.lengths==0x1c1c1c00 && r.header==0x00000036);
    }
    for(unsigned n=0;n<13;n++){
        LinkMock m(n);BatchReport r{};
        batch(m,m.w,base,tr,tm,r);
        assert(!m.commands && m.read(0x50)==tr && m.read(0x60)==1);
        assert(m.uic==(n<4?2u:n<9?3u:4u));
        assert(r.error==(n==0||n==3?0x30u:n<4?0x31u:n<9?0x32u:n==9?0x33u:0x34u));
    }
    for(unsigned n=13;n<=14;n++){
        LinkMock m(n);BatchReport r{};
        batch(m,m.w,base,tr,tm,r);
        assert(m.uic==4 && m.commands==4 && r.restored==1 && r.stage==8);
        assert(r.txBefore==1 && r.txAfter==2 && r.wake==WakeEvidence::observedExit);
        assert(m.waits==(n==13?149u:2u));
    }
    constexpr unsigned errors[]={20,21,21,18,14,16,16,12,12,19};
    for(unsigned n=0;n<10;n++){
        RestoreMock m(n);BatchReport r{};
        batch(m,m.w,base,tr,tm,r);
        assert(r.error==errors[n] && r.stage==(n<3?6u:5u) && !r.restored);
        assert(m.commands==4 && m.uic==4 && m.read(0x50)==(n==2?tr:base));
        assert(m.read(0x60)==(n==1 || n==2?0u:1u));
        auto writes=m.writes;
        batch(m,m.w,base,tr,tm,r);
        assert(writes==m.writes && r.error==errors[n]);
    }
    for(unsigned f=0;f<=19;f++){
        Mock m(f);BatchReport r{};
        batch(m,m.w,f==18?0x1000:base,tr,f==19?tr:tm,r);
        assert(m.commands==(!f||f==16?4u:f==15?2u:f>=10 && f<=17?1u:0u));
        if(!f)assert(r.stage==8 && !r.error && r.restored && r.device==0x03100102 && m.read(0x50)==tr);
        else assert(r.error && !r.restored);
        if((f<=4 && f) || f>=18)assert(!m.writes);
        if(f==10 || f==15)assert(m.read(0x58)==1 && m.read(0x50)==base && m.waits==500);
        auto before=m.writes;
        batch(m,m.w,base,tr,tm,r);assert(m.writes==before);
    }
}
