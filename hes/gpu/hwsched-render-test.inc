#include <initializer_list>
#include "hwsched_render.h"
struct RenderModel: Firmware {
    static constexpr uint64_t kernel=0x2000000018000ull, process=0x100000000ab000ull;
    static constexpr uint32_t ib=0x70bf8003;
    uint64_t table=kernel;
    unsigned unreg=0,changes=0,last=1,sequence=1,unregisterData=0;
    bool registered=true, canSwitch=true, wrongTable=false, idleOk=true;
    uint32_t pages[2049]{},big[1024]{},words[4*160]{};
    Render r{};
    RenderModel(): Firmware(Normal) {
        h.notify=ack;
        pages[1]=queueVA+48; pages[2]=1012; pages[5]=pages[6]=12;
        pages[2048]=0xdecaf;
        s[2]=1; s[4]=0x5e9a8401;
        for(unsigned i=0;i<160;++i) {
            words[4*i]=ib; words[4*i+1]=0x4000+4096*i; words[4*i+2]=31;
            words[4*i+3]=i==159?0xfffff:823+i;
        }
    }
    Result adopt(bool retired=true) {
        Report rp{}; rp.step=11; rp.retired=retired;
        return r.adopt(h,*this,{pages,s,queueVA,0x302000,queueVA+4096,table},rp,big);
    }
    bool valid(uint64_t t) { return table==t; }
    bool change(uint64_t t) {
        assert(!registered && idleOk);
        ++changes;
        if (!wrongTable) table=t;
        return canSwitch;
    }
    bool idle() {return idleOk;}
    unsigned trace=0;
    bool lateRetire=false;
    void delay() {
        if (lateRetire && ++delays==3) {
            uint32_t retire[]={0x485,1,last,0};
            emit(retire,4);
        }
    }
    static int ack(void *cookie) {
        auto &f=*static_cast<RenderModel *>(static_cast<Firmware *>(cookie));
        auto w=[&](unsigned i){ return f.shared[1024+((f.shared[16]+i)&1023)]; };
        unsigned tx=w(0),id=tx&255;
        assert(w(1)==1);
        if (id==129) {
            assert(f.registered && w(2)==f.last && f.s[2]==f.last);
            if (f.scenario==NoReply) return 0;
            f.registered=false; ++f.unreg;
        } else if (id==128) {
            assert(!f.registered && w(2)==32 && w(3)==uint32_t(f.table) && w(4)==(f.table>>32));
            assert(!f.s[2] && !f.pages[5] && !f.pages[6] && f.pages[2048]==0xdecaf);
            f.last=0;
        } else {
            assert(id==134 && !f.registered && w(2)==0x302000 && w(4)==0x302008 &&
                   w(9)==queueVA && w(10)==queueVA+4096);
            f.registered=true;
        }
        f.shared[16]=f.shared[17];
        uint32_t reply[]={0x10300|id,tx,id==129?f.unregisterData:0};
        f.emit(reply,3);
        return 0;
    }
    unsigned reached=5;
    const unsigned *cuts=nullptr;
    bool dispatch(unsigned mask) {
        ++doorbells;
        auto w=[&](unsigned i){ return pages[12+((pages[5]+i)%1012)]; };
        unsigned count=w(6),n=count>82?8:8+count*3,pad=(n+3)&~3u;
        assert(mask==4 && registered && w(1)==1 && w(3)==++last && !w(4) && !w(5));
        assert(w(0)==(((++sequence&4095)<<20)|(n<<8)|130));
        assert(w(2)==(count>82?544u:32u) && w(7)==(count>82?0x61007000u:0u));
        assert((pages[5]+pad)%1012==pages[6]);
        for(unsigned i=n;i<pad;i++) assert(w(i)==0xfafafafa);
        if(trace) {
            if(cuts) {
                assert(count==13 && pad==48);
                unsigned begin=0;
                for(unsigned i=0;i<6;++i){
                    unsigned end=i==5?words[3]:cuts[i],d=11+i*6;
                    uint64_t addr=((uint64_t(words[2])<<32)|words[1])+4*begin;
                    assert(w(d)==uint32_t(addr) && w(d+1)==addr>>32 && w(d+2)==4*(end-begin));
                    begin=end;
                    if(i==5)break;
                    unsigned off=64+4*i;
                    assert(w(d+3)==0x302000+4*off && !w(d+4) && w(d+5)==16);
                    assert(s[off]==0x703d8003 && s[off+1]==0x302028+4*i && !s[off+2] && s[off+3]==i+1);
                    assert(!s[10+i]);if(i<reached)s[10+i]=i+1;
                }
            } else assert(count==3 && pad==20 && w(11)==words[1] && w(12)==words[2] && w(13)==4*words[3]);
            for(unsigned side=0;side<2;++side){
                unsigned off=32+side*16,desc=8+side*(count-1)*3;
                const bool br=side && trace==4;
                assert(w(desc)==0x302000+4*off && !w(desc+1) && w(desc+2)==(br?24u:16u));
                if(br) {
                    assert(s[off]==0x70970001 && s[off+1]==1);
                    off+=2;
                }
                assert(s[off]==0x703d8003 && s[off+1]==0x302020+4*side && !s[off+2] && s[off+3]==trace);
                assert(!s[8+side]);
                if(!side || scenario!=NoEop)s[8+side]=trace;
            }
        } else for(unsigned i=0;i<count*3;i++)
            assert((count>82?big[i]:w(8+i))==words[i/3*4+1+i%3]*(i%3==2?4:1));
        if (scenario==NoNotify) return false;
        if (scenario!=NoConsume) pages[5]=pages[6];
        if (scenario!=NoEop) s[2]=last;
        uint32_t retire[]={0x485,1,last-(scenario==Stale),0};
        if (scenario!=NoReply) emit(retire,4);
        return true;
    }
    Result issue(unsigned count,bool reset=false) {return r.submit(h,*this,words,4*count,ib,reset);}
};
static void checkRender() {
    using M=RenderModel;
    M traced;
    assert(traced.adopt()==Ack);
    assert(traced.r.submit(traced.h,traced,traced.words,8,M::ib,false,3)==Invalid);
    for(unsigned i=0;i<83;++i)assert(traced.issue(1)==Ack);
    traced.trace=3;
    assert(traced.r.submit(traced.h,traced,traced.words,4,M::ib,false,3)==Ack);
    assert(traced.s[8]==3 && traced.s[9]==3 && traced.s[4]==0x5e9a8401);
    traced.trace=4;
    assert(traced.r.submit(traced.h,traced,traced.words,4,M::ib,false,4)==Ack);
    assert(traced.s[8]==4 && traced.s[9]==4 && traced.s[4]==0x5e9a8401);
    unsigned cuts[]={342,699,703,707,815};
    traced.cuts=cuts;
    traced.words[1]=0xfffffff0;
    assert(traced.r.submit(traced.h,traced,traced.words,4,M::ib,false,4,cuts)==Ack);
    assert(traced.s[14]==5 && traced.s[9]==4);
    for(unsigned stop=0;stop<=5;++stop) {
        M paused;
        assert(paused.adopt()==Ack);
        paused.scenario=NoEop;paused.trace=4;paused.cuts=cuts;paused.reached=stop;
        assert(paused.r.submit(paused.h,paused,paused.words,4,M::ib,false,4,cuts)==Timeout);
        assert(paused.s[8]==4 && !paused.s[9]);
        for(unsigned i=0;i<5;++i)assert(paused.s[10+i]==(i<stop?i+1:0));
    }
    cuts[3]=703;
    assert(traced.r.submit(traced.h,traced,traced.words,4,M::ib,false,4,cuts)==Invalid);
    traced.cuts=nullptr;
    traced.scenario=NoEop;
    assert(traced.r.submit(traced.h,traced,traced.words,4,M::ib,false,4)==Timeout);
    assert(traced.s[8]==4 && !traced.s[9]);
    M a;
    assert(a.adopt()==Ack);
    assert(a.r.switchTo(a.h,a,M::process)==Ack);
    for(unsigned i=0;i<4100;i++)assert(a.issue(1+i%160,i==8)==Ack);
    assert(a.r.switchTo(a.h,a,M::kernel)==Ack && a.changes==2 && a.unreg==3);
    assert(a.issue(1)==Ack && a.r.ts==1 && a.r.events.retired==1);
    for (Scenario sc:{NoConsume,NoEop,NoReply,Stale,NoNotify}) {
        M b;
        assert(b.adopt()==Ack);
        b.scenario=sc;
        b.r.events.rx=0x2510386;
        assert(b.issue(83)==(sc==NoNotify?Transport:sc==Stale?Unexpected:Timeout));
        if(sc==NoReply || sc==NoNotify)assert(!b.r.events.rx);
        assert(b.r.switchTo(b.h,b,M::process)!=Ack && !b.changes);
    }
    M c; assert(c.adopt()==Ack);
    assert(c.issue(0)==Invalid && c.issue(161)==Invalid);
    auto reject=[&](unsigned index,unsigned value) {
        unsigned saved=c.words[index];
        c.words[index]=value;
        assert(c.issue(160)==Invalid);
        c.words[index]=saved;
    };
    reject(0,1); reject(1,3); reject(3,0); reject(639,0x100000);
    assert(c.r.submit(c.h,c,c.words,3,M::ib,false)==Invalid);
    assert(c.doorbells==0);
    c.pages[5]=1024; assert(c.issue(1)==Invalid && !c.doorbells);
    M d; assert(d.adopt()==Ack); d.scenario=NoReply;
    assert(d.r.switchTo(d.h,d,M::process)==Timeout && !d.changes && d.s[2]==1);
    for(unsigned data:{1u,0x80000000u,~0u}){
        M u; assert(u.adopt()==Ack); u.unregisterData=data;
        assert(u.r.switchTo(u.h,u,M::process)==(data==1?Ack:Rejected));
        assert(u.changes==unsigned(data==1));
    }
    M legacy; assert(legacy.adopt()==Ack); legacy.scenario=OldFeatureData;
    legacy.unregisterData=1;
    assert(legacy.r.switchTo(legacy.h,legacy,M::process)==Rejected && !legacy.changes);
    M e; assert(e.adopt()==Ack); e.idleOk=false;
    assert(e.r.switchTo(e.h,e,M::process)==Fault && !e.changes);
    M f; assert(f.adopt()==Ack); f.wrongTable=true;
    assert(f.r.switchTo(f.h,f,M::process)==Fault && !f.doorbells);
    M g; assert(g.adopt(false)==Timeout);
    M h; h.lateRetire=true;
    assert(h.adopt(false)==Ack && h.delays==3 && h.issue(82)==Ack);
    M i; assert(i.adopt()==Ack); i.canSwitch=false;
    assert(i.r.switchTo(i.h,i,M::process)==Fault && !i.doorbells && !i.registered);
    M j; assert(j.adopt()==Ack);
    j.pages[6]=16; assert(j.issue(1)==Invalid && !j.doorbells);
    std::puts("HWSCHED render: 4100 jobs, IB counts 1..160, sequence and queue wraps, VM handoff and failure paths passed");
}
