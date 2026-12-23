#include <initializer_list>
#include "canoe_mcq.h"
#include "canoe_idle.h"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace hesufs;
struct Mock {
    alignas(4096) unsigned ram[131072]{};
    volatile unsigned *mem=ram;
    unsigned base=0xbf510000,task=0xc1001000;
    unsigned reg[0x22000/4]{},clk[64]{};
    unsigned bad=0,pending=0,arms=0,signals=0,ops=0,changes=0;
    bool pinned=true;
    Mock(){
        reg[0]=0xd5c7031f;reg[1]=0x80007;reg[2]=0x400;
        reg[0x20/4]=0x400;reg[0x30/4]=0x10f;reg[0x34/4]=1;
        reg[0x50/4]=base;reg[0x60/4]=1;reg[0x70/4]=task;
        for(unsigned i=0;i<3;i++)clk[CanoeIdle::rcg(i)/4+1]=0x80000503;
        for(unsigned i=15360;i<16384;i++)ram[i]=0xdeadbeef;
    }
    unsigned inventories=0,failScan=0,failCurrent=0,currentChecks=0;
    bool held(){return pinned && ++inventories!=failScan;}
    bool current(){return pinned && ++currentChecks!=failCurrent;}
    bool mapQueues(unsigned a){return a==4096 || a==0x1c000;}
    unsigned samples=0,barriers=0,page=~0u,flip=0;
    unsigned snapshotRead(unsigned a){
        if(page==~0u)page=a>>12;
        assert(page==(a>>12));
        return rd(a)^(++samples==flip);
    }
    void snapshotEnd(){assert(page!=~0u);page=~0u;++barriers;}
    unsigned rd(unsigned a){assert(a<sizeof reg && !(a&3));return reg[a/4];}
    void wr(unsigned a,unsigned v){
        assert(a<sizeof reg && !(a&3));
        ++ops;
        if(a==0x20 || (a>=0x21000 && (a&255)==192)){reg[a/4]&=~v;return;}
        if(a==0x90){
            assert(v==0x17 || v==0x18);
            if(bad!=7)reg[8]=v==0x17?0x440:0x420;
        }
        if(a==0x21004 || a==0x21104){
            unsigned q=(a-0x21004)/256;
            assert(!(pending&(1u<<q)));pending|=1u<<q;
        }
        reg[a/4]=v;
    }
    unsigned syncs=0;
    void syncData(unsigned off,unsigned len){
        assert(off>=65536 && !(off&4095) && len && len<=28*4096 && off+len<=524288);
        ++syncs;
    }
    void sync(unsigned bytes){
        assert(bytes<=61440);
        if(bad==1 && bytes>4096)ram[512/4+24]^=4096;
    }
    bool arm(unsigned n){arms=n;return bad!=9;}
    bool disarm(unsigned n){return n==arms;}
    void wait(unsigned,bool=false){
        assert(pending);
        if(bad==2)return;
        unsigned q=(pending&2)?1:0,b=CanoeMcq::op(q);
        unsigned head=rd(b),tail=rd(b+4);
        assert(tail==((head+32)&511));
        auto d=ram+(CanoeMcq::sq(q)+head)/4;
        auto c=ram+(d[4]-base)/4;
        auto p=reinterpret_cast<unsigned char *>(c);
        assert(p[16]==0x28 && p[3]==q && d[0]==0x05000000 && p[24]<=28);
        unsigned lba=0;
        for(unsigned j=18;j<22;j++)lba=(lba<<8)|p[j];
        assert(c[27]+1==p[24]*4096u && c[24]-base+c[27]<(c[24]-base>=65536?524288:61440));
        for(unsigned j=0;j<p[24];j++)ram[(c[24]-base)/4+1024*j]=lba+j;
        auto e=ram+(CanoeMcq::cq(q)+head)/4;
        e[0]=d[4]+(bad==3?128:q);e[4]=bad==4;
        c[8]=0x21|(q<<24);c[9]=bad==5;
        reg[b/4]=tail;reg[(b+132)/4]=bad==6?96:tail;
        reg[(b+192)/4]=1;reg[8]|=CanoeMcq::event;
        pending&=~(1u<<q);++signals;
    }
    void delay(){}
    unsigned gcc(unsigned a){return clk[a/4];}
    void putGcc(unsigned a,unsigned v){
        ++changes;
        clk[a/4]=bad==8?v:(v&~1u);
        for(unsigned i=0;i<3;i++)if(a==CanoeIdle::rcg(i)+4)clk[a/4]=v;
    }
};
// Consume SQ entries in order, return their CQEs in a different order.
// Hold tag zero until every other slot has been refilled and drained.
struct StreamMock:Mock {
    alignas(4096) unsigned extra[CanoeMcq::extraBytes/4]{};
    unsigned usedQueues=0; uint64_t client=0;
    static constexpr uint64_t extension=0x123450000ull;
    unsigned scatterPages=0;
    uint64_t cmdAddress[16]{};
    unsigned *command(uint64_t addr){
        if(addr<extension)return ram+(addr-base)/4;
        assert(addr-extension<sizeof extra);
        return extra+(addr-extension)/4;
    }
    unsigned *ring(unsigned offset){
        return offset<CanoePool::bytes?ram+offset/4:extra+(offset-CanoePool::bytes)/4;
    }
    unsigned inflight=0,queue[16]{},first=16;
    StreamMock(){base=reg[0x50/4]=0xbf580000;}
    void syncData(unsigned off,unsigned len){
        if(off>=CanoePool::bytes){
            assert(off+len<=CanoePool::bytes+sizeof extra);return;
        }
        if(off<4096){assert(!(off%128) && (len==128 || len==512));return;}
        Mock::syncData(off,len);
    }
    void wr(unsigned a,unsigned v){
        if(a<0x21000 || a>=0x21a00 || (a&255)!=4){Mock::wr(a,v);return;}
        unsigned b=a-4,q=(b-0x21000)/256;
        assert(v==((rd(b)+32)&511));
        usedQueues|=1u<<q;
        auto d=ring(CanoeMcq::sq(q))+rd(b)/4;
        uint64_t addr=uint64_t(d[4])|(uint64_t(d[5])<<32);
        auto c=command(addr);
        unsigned id=c[0]>>24;
        assert(id<16 && !(inflight&(1u<<id)));
        cmdAddress[id]=addr;
        if(scatterPages){
            assert(addr==extension+16384+640*id);
            assert(d[7]==0x180000+scatterPages && !c[8]);
            assert(__builtin_bswap32(c[3])==scatterPages*4096);
            for(unsigned j=0;j<scatterPages;j++){
                auto prd=c+24+4*j;
                assert((uint64_t(prd[1])<<32|prd[0])==client+j*8192);
                assert(!prd[2] && prd[3]==4095);
            }
        }else{
        assert(addr==base+CanoeMcq::ucd(id));
        assert(c[0]==(0x4001|(id<<24)) && (uint64_t(c[24])|(uint64_t(c[25])<<32))==(client?client:base+CanoePool::offset(id)));
        assert(d[7]==0x180001 || d[7]==0x180002);
        unsigned extra=d[7]==0x180002?c[31]+1:0;
        assert(c[27]+1+extra==__builtin_bswap32(c[3]) && c[8]==0);
        assert((c[27]+1+extra)==reinterpret_cast<unsigned char *>(c)[24]*4096u);
        }
        queue[id]=q;inflight|=1u<<id;
        reg[b/4]=reg[a/4]=v;
    }
    void complete(){
        unsigned id=31-__builtin_clz(inflight),q=queue[id],b=CanoeMcq::op(q);
        if(first==16)first=id;
        auto c=command(cmdAddress[id]);
        auto p=reinterpret_cast<unsigned char *>(c);
        unsigned lba=0;
        for(unsigned i=18;i<22;i++)lba=(lba<<8)|p[i];
        if(!client){
            ram[CanoePool::offset(id)/4]=lba;
            if(!scatterPages && c[28])ram[(c[28]-base)/4]=lba+(c[27]+1)/4096;
        }
        auto e=ring(CanoeMcq::cq(q))+rd(b+132)/4;
        e[0]=unsigned(cmdAddress[id])+q+(bad==3?128:0);
        e[1]=unsigned(cmdAddress[id]>>32)^(bad==10);
        if(bad==7)e[0]=base+CanoeMcq::ucd(id^1);
        e[4]=bad==4;
        c[8]=0x21|((id^(bad==5))<<24);
        reg[(b+132)/4]=bad==6?7:(rd(b+132)+32)&511;
        reg[(b+192)/4]=1;reg[8]|=CanoeMcq::event;
        inflight&=~(1u<<id);
    }
    void wait(unsigned,bool=false){
        assert(inflight);
        if(bad==2)return;
        do{complete();}while(bad==8 && inflight);
    }
};
struct Feed {
    StreamMock &io;
    CanoePool pool{};
    unsigned left=0,count=0;
    void add(){assert(pool.submit(57510656+left,1+left%7)<16);--left;}
    unsigned pop(CanoePool::Job &j){
        auto id=pool.take();
        if(id<pool.slots)j=pool.job[id];
        return id;
    }
    void ready(unsigned id){
        if(!pool.job[id].client)assert(io.ram[pool.offset(id)/4]==pool.job[id].lba);
        pool.finish(id,pool.slots,true);pool.release(id);++count;
        if(left)add();
    }
};
static void resetMock(StreamMock &sim){
    sim=StreamMock{};sim.mem=sim.ram;
}
int main(){
    for(unsigned fault:{0u,2u,3u,4u,5u,6u,7u,8u,9u}){
        static StreamMock sim;
        resetMock(sim);
        CanoeMcq ctl;ctl.macDepth=16;
        assert(ctl.start(sim));
        Feed feed{sim};
        feed.left=100;
        for(unsigned j=0;j<16;j++)feed.add();
        sim.bad=fault;
        if(fault && fault!=8){
            assert(!ctl.stream(sim,feed) && ctl.failed && !feed.count);
            continue;
        }
        while(feed.pool.n)assert(ctl.stream(sim,feed));
        assert(ctl.peak==16 && sim.first==15 && ctl.completed==100 && feed.count==100);
        assert(!ctl.refills);
        assert(!sim.inflight && ctl.drained(sim));
        for(unsigned j=15360;j<16384;j++)assert(sim.ram[j]==0xdeadbeef);
    }
    for(uint64_t pa:{0x123450000ull,0x123450001ull,0xbf580000ull,0x1000000000ull}){
        static StreamMock sim;
        resetMock(sim);sim.client=pa;
        CanoeMcq ctl;assert(ctl.start(sim));
        Feed feed{sim};feed.left=1;feed.add();
        feed.pool.job[0].client=pa;
        bool valid=pa==0x123450000ull;
        assert(ctl.stream(sim,feed)==valid);
        assert(sim.usedQueues==unsigned(valid) && !sim.syncs);
    }
    for(unsigned fault=0;fault<=13;fault++){
        static StreamMock sim;
        resetMock(sim);sim.client=0x240000000ull;
        CanoeMcq ctl;ctl.macDepth=16;ctl.extraBus=sim.extension;ctl.extraMem=sim.extra;
        assert(ctl.start(sim));
        Feed feed{sim};
        unsigned tag=feed.pool.submit(57510656+456,28,sim.client,nullptr,sim.client+28*4096);
        assert(tag==15);
        auto &j=feed.pool.job[tag];
        switch(fault){
          case 1: ++j.client2;break;
          case 2: j.client2=j.client;break;
          case 3: j.client2=j.client+27*4096;break;
          case 4: j.client2=j.client-27*4096;break;
          case 5: j.client2=sim.base-27*4096;break;
          case 6: j.client2=sim.extension-27*4096;break;
          case 7: j.client2=(1ull<<36)-27*4096;break;
          case 8: j.extra--;break;
          case 9: j.second=0;break;
          case 10: ++j.lba;break;
          case 11: j.sg=&feed.pool.scatter[tag];break;
          case 12: j.client=0;break;
          case 13: j.extra=0;break;
        }
        assert(ctl.stream(sim,feed)==!fault);
        assert(sim.usedQueues==unsigned(!fault) && feed.count==unsigned(!fault) && !sim.syncs);
        if(fault)assert(ctl.failed==17 && !sim.inflight);
    }
    puts("Two-PRD client bounds, overlap, group and malformed slot checks OK");
    for(unsigned n=2;n<=28;n++)for(unsigned fault:{0u,3u,10u,11u}){
        static StreamMock sim;
        resetMock(sim);sim.client=0x240000000ull;sim.scatterPages=n;
        CanoeMcq ctl;ctl.macDepth=16;
        ctl.extraBus=sim.extension;ctl.extraMem=sim.extra;
        assert(ctl.start(sim));sim.bad=fault;
        Feed feed{sim};
        CanoePool::Scatter sg;
        for(unsigned i=0;i<n;i++)assert(sg.append(sim.client+8192*i,sim.base));
        assert(!sg.append(sim.client,sim.base));
        if(fault==11)sg.pa[n-1]=sim.extension;
        assert(feed.pool.submit(57510656,n,sim.client,&sg)==15);
        assert(ctl.stream(sim,feed)==!fault);
        assert(feed.count==unsigned(!fault) && !sim.syncs);
        if(fault==11)assert(!sim.usedQueues);
    }
    puts("2..28 discontiguous pages, 64-bit UCD and PRDs, bad completions and alias rejection OK");
    for(unsigned available:{2u,3u,4u,6u,8u,9u,10u,16u}){
        static StreamMock sim;
        resetMock(sim);
        sim.reg[1]=0x80000|(available-1);
        CanoeMcq ctl;ctl.macDepth=16;
        ctl.extraBus=0x123450000ull;ctl.extraMem=sim.extra;
        assert(ctl.start(sim) && ctl.rings==(available>10?10:(available&~1u)) && ctl.maximumQueues==available);
        assert(ctl.drained(sim));
        if(ctl.rings>2){
            sim.reg[(ctl.cfg+128+8)/4]^=1;
            assert(!ctl.drained(sim));
        }
    }
    // A polling ring outside the initial IRQ mask must still be validated
    // before its first doorbell. Flip each of its 16 configuration/cursor words.
    for(unsigned lane=0;lane<2;lane++)for(unsigned word=0;word<=16;word++){
        static StreamMock sim;
        resetMock(sim);
        sim.reg[1]=0x8000f;
        CanoeMcq ctl;ctl.macDepth=16;ctl.extraBus=sim.extension;ctl.extraMem=sim.extra;
        assert(ctl.start(sim) && ctl.rings==10);
        assert(ctl.drained(sim,true,3) && sim.samples==40);
        Feed feed{sim};feed.left=2;feed.add();feed.add();
        sim.flip=word?sim.samples+word:0;
        assert(ctl.pump(sim,feed,lane)==!word);
        assert(sim.page==~0u);
        if(word)assert(ctl.failed==17 && sim.usedQueues==(1u<<lane) && !feed.count);
        else assert(sim.usedQueues==(5u<<lane) && feed.count==2);
    }
    puts("Both lanes reject 16 stale polling-ring words before the affected SQ doorbell OK");
    for(unsigned depth=1;depth<=16;depth++){
        static StreamMock sim;
        resetMock(sim);
        CanoeMcq ctl;ctl.macDepth=depth;
        assert(ctl.start(sim));
        Feed feed{sim};feed.left=48;
        for(unsigned i=0;i<16;i++)feed.add();
        while(feed.pool.n)assert(ctl.stream(sim,feed));
        assert(ctl.peak==depth && ctl.completed==48);
        if(depth>1 && depth<16)assert(ctl.refills);
    }
    puts("Sixteen tags, reversed and coalesced CQEs, live refill, faults and wrap OK");
    static Mock wide;
    wide.base=wide.reg[0x50/4]=0xbf580000;
    CanoeMcq engine;
    assert(engine.start(wide));
    CanoePool pool;
    for(unsigned n=1;n<=28;n++){
        unsigned a=pool.submit(57510656,n),b=pool.submit(61049088,29-n);
        assert(pool.take()==a && pool.take()==b && engine.wideRead(wide,pool,a,b));
        for(unsigned j=0;j<n;j++)assert(wide.ram[pool.offset(a)/4+1024*j]==57510656+j);
        for(unsigned j=0;j<29-n;j++)assert(wide.ram[pool.offset(b)/4+1024*j]==61049088+j);
        pool.finish(a,b,true);pool.release(a);pool.release(b);
    }
    assert(wide.syncs==112);
    assert(pool.submit(61774592,28)==0 && pool.take()==0);
    assert(engine.wideRead(wide,pool,0,pool.slots));
    assert(!engine.wideRead(wide,pool,0,0));
    assert(!CanoeMcq::allowed(61049087,2,true));
    for(unsigned j=15360;j<16384;j++)assert(wide.ram[j]==0xdeadbeef);
    Mock io;CanoeMcq m;
    assert(m.start(io));
    for(unsigned n=0;n<=40;n++){
        io.samples=io.barriers=0;io.flip=n;
        assert(m.drained(io)==(n==0));
        assert(io.page==~0u && io.samples==(n?n:40));
        if(!n)assert(io.barriers==5);
    }
    io.flip=0;
    io.inventories=0;
    for(unsigned i=1;i<=28;i++){
        unsigned n=1+(i-1)%14;
        assert(m.read(io,57510656+i,n));
        for(unsigned j=0;j<n;j++)assert(io.ram[1024*(j+1)]==57510656+i+j);
        for(unsigned j=15360;j<16384;j++)assert(io.ram[j]==0xdeadbeef);
    }
    assert(io.inventories==56);
    for(unsigned n:{1u,2u}){
        Mock sim;CanoeMcq q;assert(q.start(sim));
        sim.inventories=0;sim.failScan=n;
        assert(!q.read(sim,57510656,14) && q.failed==(n==1?6u:12u));
        assert(sim.signals==(n==1?0u:2u) && !q.completed);
        assert(!q.read(sim,57510656,1));
    }
    for(unsigned n:{1u,2u,5u}){
        Mock sim;CanoeMcq q;assert(q.start(sim));
        sim.failCurrent=n;
        assert(!q.read(sim,57510656,14) && q.failed==(n==1?5u:n==2?10u:14u));
        assert(!q.completed && !q.read(sim,57510656,1));
    }
    assert(m.pairs==14 && m.completed==42 && io.signals==42);
    assert(!CanoeMcq::allowed(61049087,2) && !CanoeMcq::allowed(61802236,1));
    assert(!CanoeMcq::allowed(~0u,14) && !CanoeMcq::allowed(57510656,15));
    for(unsigned f:{1u,2u,3u,4u,5u,6u,9u}){
        Mock sim;CanoeMcq q;assert(q.start(sim));sim.bad=f;
        assert(!q.read(sim,57510656,14) && q.failed);
        unsigned ops=sim.ops;
        assert(!q.read(sim,57510656,1) && ops==sim.ops);
    }
    for(unsigned off:{0u,4u,0x30u,0x50u,0x60u,0x70u,0x20u,0x34u}){
        Mock sim;CanoeMcq q;sim.reg[off/4]=0;
        assert(!q.start(sim) && !q.failed && !sim.ops);
    }
    Mock high;high.reg[1]=0xe00007;CanoeMcq highQ;
    assert(highQ.start(high) && highQ.cfg==0x1c000 && highQ.read(high,57510656,14));
    Mock gap;gap.reg[1]=0x200007;CanoeMcq badMap;
    assert(!badMap.start(gap) && !gap.ops);
    CanoeIdle idle;
    for(unsigned n=0;n<4;n++){
        assert(idle.enter(io) && idle.sleeping);
        for(unsigned i=0;i<3;i++)assert(io.gcc(idle.rcg(i)+4)==0x80000605);
        assert(idle.resume(io) && !idle.sleeping && m.drained(io));
        for(unsigned i=0;i<3;i++)assert(io.gcc(idle.rcg(i)+4)==0x80000503);
    }
    for(unsigned fault:{7u,8u}){
        Mock sim;CanoeIdle p;sim.bad=fault;assert(!p.enter(sim));
        if(fault==7)assert(!sim.changes);
    }
    Mock other;CanoeIdle off;other.clk[0x38/4]=0x123;
    assert(off.enter(other) && off.disabled && !other.changes && !other.ops);
    puts("MCQ wrap, reversed completions, pinned faults, extents, H8 and OPP readback OK");
}
