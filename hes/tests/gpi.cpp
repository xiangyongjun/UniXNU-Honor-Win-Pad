#include "../package/HesGpi.h"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace hes;
using S=GpiSpi;
static void context(){
    alignas(4096) static uint64_t pages[GpiSpace::size/8];
    constexpr uint64_t pa=0x103000000;
    assert(!GpiSpace::build(pages,pa+1) && !GpiSpace::build(pages,(1ull<<36)-4096));
    assert(GpiSpace::build(pages,pa));
    unsigned mapped=0;
    for(unsigned i=0;i<2048;++i)if(pages[i]){
        ++mapped;
        if(i<=1024){
            assert((i==0 || i==513 || i==1024) && pages[i]==(pa+(1+i/512)*4096+3));
        }else{
            assert(i>=1536 && i<1544);
            unsigned n=i-1536;
            assert((pages[i]&0xffffff000ull)==pa+GpiSpace::tables+n*4096);
            assert(bool(pages[i]&128)==(n>=1 && n<=4));
        }
    }
    assert(mapped==11);
    uint64_t list[GpiSpace::count];
    for(unsigned i=0;i<GpiSpace::count;i++)list[i]=pa+(GpiSpace::count-i)*0x3000;
    assert(GpiSpace::buildPages(pages,list));
    assert(pages[0]==(list[1]|3) && pages[513]==(list[2]|3) && pages[1024]==(list[3]|3));
    for(unsigned i=0;i<8;i++)assert((pages[1536+i]&0xffffff000ull)==list[4+i]);
    const uint64_t initial=pages[0];
    list[11]=list[0];assert(!GpiSpace::buildPages(pages,list));
    list[11]=1ull<<36;assert(!GpiSpace::buildPages(pages,list));
    list[11]=pa+1;assert(!GpiSpace::buildPages(pages,list));
    assert(pages[0]==initial);
    for(unsigned test=0;test<16;test++){
        alignas(4096) uint32_t gr[1024]{},attrs[1024]{},cb[1024]{};
        gr[512]=0x80000060;gr[514]=0x80020800;gr[770]=2;
        gr[515]=0x80000040;gr[771]=3;gr[772]=0x20004;gr[773]=0x20005;
        cb[0]=0xe0;cb[4]=0x60;cb[22]=0x400;
        attrs[4]=0x100ff;
        hesufs::Inventory inv;
        for(unsigned i=0;i<116;i++){
            inv.match[i]=gr[512+i];inv.route[i]=inv.match[i]>>31?gr[768+i]:0;
        }
        if(test==1)inv.match[7]=0x800f00b0;
        if(test==2){inv.match[6]=0x800000ab;inv.route[6]=4;}
        if(test==3)gr[516]=0x800000b6;
        if(test==4)gr[772]=3;
        if(test==5)attrs[4]=0x1f300;
        if(test==6)cb[0]|=1;
        if(test==7)cb[8]=0x1000;
        if(test==8)cb[22]|=2;
        if(test==9)cb[0x7f4/4]=1;
        if(test==10)gr[18]=1;
        if(test==11)inv.match[7]=0x800f00a0;
        if(test==12)gr[773]=3;
        if(test==13)gr[517]=0x800000a3;
        if(test==14)inv.match[4]=0x123;
        if(test==15){inv.match[4]=gr[516]=0xb6;inv.match[5]=gr[517]=0xa3;}
        GpiDomain d;
        bool ok=d.attach(gr,attrs,cb,pa,inv);
        assert(ok==(test==0 || test==15) && ok==d.live());
        assert(gr[512]==0x80000060 && !gr[768] && gr[514]==0x80020800 && gr[770]==2 &&
               gr[515]==0x80000040 && gr[771]==3);
        if(ok){
            assert(attrs[4]==0x1f300 && attrs[0x800/4+4]==1);
            assert(gr[516]==0x800000b6 && gr[772]==4 && cb[0x610/4]==4);
            assert(gr[517]==0x800000a3 && gr[773]==4);
            assert(!d.attach(gr,attrs,cb,pa,inv));
            gr[773]^=1;assert(!d.live());gr[773]^=1;
            gr[517]^=1;assert(!d.live());gr[517]^=1;
            gr[516]^=1;assert(!d.live());gr[516]^=1;
            cb[22]|=2;assert(!d.live());
        }else {
            assert(gr[516]==(test==3?0x800000b6:0) && gr[772]==(test==4?3:0x20004));
            assert(gr[517]==(test==13?0x800000a3:0) && gr[773]==(test==12?3:0x20005));
        }
    }
}
static void routes(){
    using Plan=hesufs::TouchRoutes;
    for(unsigned variant=0;variant<7;variant++){
        alignas(4096) uint32_t gr[1024]{},attrs[1024]{},cb[1024]{};
        gr[0]=0x002d0406;gr[8]=0x4c017e74;gr[9]=0x60000051;gr[10]=0x5211;
        gr[512]=0x80000060;gr[514]=0x80020800;gr[770]=2;
        gr[515]=0x80000040;gr[771]=3;
        gr[516]=0xabc;gr[772]=0x20009; // historic entry not ours
        gr[773]=0x30001; // never claim invalid type
        bool dual=variant!=1 && variant!=2;
        if(variant==2 || variant==3){gr[520]=0x800000b6;gr[776]=7;}
        if(variant==4){gr[520]=0x80000088;gr[776]=4;}
        if(variant==5)gr[520]=0x800000a3;
        if(variant==6){gr[519]=0xb6;gr[521]=0xa3;gr[775]=0x20003;gr[777]=0x2000a;}
        cb[0]=0xe0;cb[4]=0x60;cb[22]=0x400;
        attrs[4]=variant?0x100ff:0;
        hesufs::Inventory inv;
        auto read=[&](unsigned offset){assert(offset<4096);return gr[offset/4];};
        assert(!inv.inspect(read,true).errors);
        GpiDomain d;d.wantGpi=dual;
        auto &p=d.routes;
        bool ok=inv.chooseTouch(p,dual,read);
        assert(ok==(variant<3 || variant==6));
        if(!ok)continue;
        if(variant==6)assert(p.gpi==7 && p.qup==9);
        else assert(p.gpi==(dual?6u:Plan::none) && p.qup==(dual?7u:6u));
        assert(d.attach(gr,attrs,cb,0x200000000,inv));
        assert(d.live() && attrs[4]==0x1f300 && gr[516]==0xabc && gr[772]==0x20009 && gr[773]==0x30001);
        if(variant==2)assert(gr[520]==0x800000b6 && gr[776]==7);
        if(!dual)assert(gr[0]==0x002d0406 && !gr[768]);
        assert(inv.comparePinned(read).changed==(dual?2u:1u));
        inv.pinGpi(p);
        auto after=inv.comparePinned(read);
        assert(!after.changed && after.distinct(0) && inv.expected(true)==(dual?5u:4u));
        assert(!inv.canPinGpi(p));
        gr[768+p.qup]=9;assert(!d.live() && inv.comparePinned(read).changed);
    }
}
static void selection(){
    struct Sources {
        unsigned instance=0;
        unsigned state[S::instances][3]{};
        unsigned scratch[S::instances]{};
        unsigned read(unsigned reg){
            assert(instance<S::instances);
            if(reg==0x60 || reg==0xe0)return scratch[instance];
            assert(!reg || reg==128 || reg==4096);
            return state[instance][reg==0?0:reg==128?1:2]<<20;
        }
    } s;
    unsigned state=0;
    assert(S::choose(s,state)==S::Available && !s.instance && !state);
    for(unsigned i=0;i<S::instances;++i){
        s.state[i][0]=3;s.state[i][1]=1;s.state[i][2]=1;
        if(i+1<S::instances)assert(S::choose(s,state)==S::Available && s.instance==i+1);
    }
    assert(S::choose(s,state)==S::SeOnly);
    s.state[3][0]=2;s.scratch[3]=0x12;
    assert(S::choose(s,state)==S::Conflict);
    s.scratch[3]=0x11;
    assert(S::choose(s,state)==S::SeOnly);
    s.state[2][1]=15;assert(S::choose(s,state)==S::Conflict);
}
struct Sim {
    uint32_t regs[4096]{};
    alignas(4096) uint8_t data[0x8000]{};
    unsigned pending=0,emitted=0,mode=0,commands=0;
    bool valid=true;
    static void publish(void *,unsigned){}
    static void acquire(){}
    static void delay(){}
    bool live(){return valid;}
    unsigned read(unsigned r){assert(!(r&3) && r<0x4000);return regs[r/4];}
    void write(unsigned r,unsigned value){
        assert(!(r&3) && r<0x4000);
        regs[r/4]=value;
        if(r==0x3008 || r==0x3010){
            unsigned offset=r==0x3010?0x1000:(value&1)*128;
            unsigned code=value>>24;
            if(!code)assert(!(read(offset)&0xf00000));
            regs[offset/4]=(code==10?0:code==1?2:code==2?3:1)<<20;
            if(r==0x3010 && !code){emitted=0;regs[0x1010/4]=0x40000000;}
            commands++;
        }else if(r==0x2008){
            assert(!pending);
            pending=1;
        }else if(r==0x2000){
            assert(pending==1);
            pending=2;
        }
    }
    void begin(unsigned n){
        assert(pending==2);
        pending=0;
        assert(read(0x60)==0x10012 && read(0xe0)==0x12);
        assert(read(0x1008)==0x40000000 && read(8)==0x40001000 && read(0x88)==0x40001400);
        unsigned tail[2]={read(0x2000)-0x40001000,read(0x2008)-0x40001400};
        auto tre=[&](unsigned ch,unsigned prev){
            assert(!(tail[ch]&15) && tail[ch]<1024);
            return 0x1000+1024*ch+(tail[ch]+1024-16*prev)%1024;
        };
        auto check=[&](unsigned ch,unsigned prev,unsigned a,unsigned c,unsigned d){
            uint32_t t[4]={a,0,c,d};
            assert(!memcmp(data+tre(ch,prev),t,16));
        };
        check(1,1,0x40005000,n,0x100200);
        unsigned body=n-n%16,prev=(body!=0)+(n%16+7)/8;
        check(0,prev+2,0x03000004,0x30002,0x220001);
        check(0,prev+1,3,n,0x200801);
        if(body)check(0,prev--,0x40002000,body,body==n?0x100200:0x100001);
        for(unsigned j=0;j<body;j++)data[0x5000+j]=data[0x2000+j]^0xff;
        for(unsigned i=body;i<n;){
            const uint8_t *entry=data+tre(0,prev--);
            unsigned len=n-i>8?8:n-i;
            const uint32_t control[]={len,prev?0x110001u:0x110200u};
            assert(!memcmp(entry+8,control,8));
            for(unsigned j=0;j<len;++j)data[0x5000+i+j]=entry[j]^0xff;
            for(unsigned j=len;j<8;++j)assert(!entry[j]);
            i+=len;
        }
        assert(!prev);
        if(mode==1)return;
        for(unsigned i=0;i<2;++i){
            unsigned ch=(i^(emitted/2&1));
            if(mode==2 && i==1)break;
            if(mode==3)ch=0;
            uint32_t e[4]={0x40000000+tre(ch,1),0,0x02000000|n,(ch<<24)|0x220000};
            if((!ch && emitted&2 && n%16) || (ch && mode==12))e[2]=0x02000000|((n-1)%8+1);
            if(mode==4)e[0]+=16;
            if(mode==5)--e[2];
            if(mode==6)e[3]=0xff000000;
            if(mode==7)e[2]=0x10000000;
            if(mode==8)e[1]=1;
            if(mode==9)valid=false;
            memcpy(data+emitted*16,e,16);
            emitted=(emitted+1)%256;
        }
        regs[0x1010/4]=mode==10?0x40000003:mode==11?0x40001000:0x40000000+emitted*16;
    }
    static bool wait(unsigned n){return n<4;}
};
int main(){
    context();
    routes();selection();
    S engine;
    Sim io;
    io.regs[0]=2<<20;
    assert(!engine.start(io,io.data,3,2) && !io.commands);
    io.regs[0]=0;
    assert(engine.start(io,io.data,3,2) && io.commands==5);
    uint8_t tx[S::maxBytes]{},rx[S::maxBytes]{};
    assert(engine.transfer(io,tx,rx,S::maxBytes+1)==-22);
    for(unsigned i=0;i<600;++i){
        unsigned sizes[]={36,40,4508,4104,8192,S::maxBytes};
        unsigned n=i<64?i+1:sizes[i%6];
        for(unsigned j=0;j<n;++j)tx[j]=uint8_t(i+j);
        assert(!engine.transfer(io,tx,rx,n));
        for(unsigned j=0;j<n;++j)assert(rx[j]==uint8_t(~tx[j]));
    }
    assert(engine.stop(io));
    for(unsigned mode=1;mode<=12;++mode){
        Sim broken;
        S attempt;
        assert(attempt.start(broken,broken.data,3,2));
        broken.mode=mode;
        memset(rx,0x44,sizeof rx);
        assert(attempt.transfer(broken,tx,rx,40)==(mode<=2?-110:-5));
        assert(!attempt.running && attempt.transfer(broken,tx,rx,40)<0);
        for(auto v:rx)assert(v==0x44);
        assert(attempt.stop(broken)==(mode!=9));
        if(mode!=9){
            broken.mode=0;
            assert(attempt.start(broken,broken.data,3,2) && !attempt.transfer(broken,tx,rx,40));
        }
    }
    puts("Goodix GPI: 600 split/aligned duplex reads, 12 event faults, stream conflicts, private S1 and bounded restart OK");
}
