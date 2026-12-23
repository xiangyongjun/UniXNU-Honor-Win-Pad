#include "canoe_s1.h"
#include "context-io.h"
#include <cassert>
#include <cstdio>
using namespace hesufs;
struct Board : ContextIO {
    alignas(4096) unsigned gr[1024]{},cb[1024]{};
    alignas(4096) uint64_t mem[CanoeS1::tableCount*512]{};
    static constexpr unsigned base=0xbf580000;
    static constexpr uint64_t root=0x215000000ull,extension=0x210000000ull;
    CanoeS1 d{};
    bool busy=false,lost=false,ignore=false,timeout=false;
    unsigned writes=0,drains=0;
    Board(){
        assert(bindPages(0,gr,cb));
        gr[0]=0x1f000;gr[512]=1;
        cb[0]=d.original;cb[4]=0x60;cb[22]=0x400;cb[14]=0x55;cb[15]=0x66;
        cb[8]=0x86000000;cb[11]=1;
    }
    bool prepare(){return d.prepare(mem,root,base,extension,32768);}
    bool quiet(){return !busy;}
    bool contextOwned(unsigned a){assert(!a);return !lost;}
    void contextWrite(unsigned a,unsigned v){
        ++writes;
        if(a==0x7f0)++drains;
        if(ignore && !a && v==d.request)return;
        if(timeout && a==0x7f0)cb[0x7f4/4]=1;
        ContextIO::contextWrite(a,v);
    }
    bool waitUs(unsigned){return true;}
    uint64_t walk(uint64_t iova){
        uint64_t at=readContext64(0x20);
        for(unsigned shift=39;shift;shift-=9){
            assert(at>=root && at<root+sizeof mem);
            uint64_t entry=mem[(at-root)/8+((iova>>shift)&511)];
            if(!entry)return 0;
            assert((entry&3)==3);
            at=entry&0xffffff000ull;
            if(shift==12){
                if((iova&~4095ull)==d.msiPage)
                    assert(entry==((3ull<<53)|0x17050e4bull));
                else assert((entry&0xfff)==0xf47);
                return at;
            }
        }
        return 0;
    }
};
int main(){
    Board b;
    auto &d=b.d;
    assert(b.prepare() && d.activate(b) && d.current(b));
    for(unsigned i=0;i<128;i++){
        auto addr=b.base+4096*i;
        assert(b.walk(addr)==(i==15?0:addr));
    }
    assert(!b.walk(b.base-4096) && !b.walk(b.base+524288));
    for(unsigned i=0;i<8;i++)assert(b.walk(d.extra+4096*i)==b.extension+4096*i);
    assert(!b.walk(d.extra+32768) && !b.walk(b.extension) && !b.walk(b.root));
    assert(d.msiBus==0x1107ff040ull && !b.walk(d.msiBus) && !b.walk(CanoeIts::translator));
    assert(d.installMsi(b) && !d.installMsi(b));
    assert(b.walk(d.msiBus)==0x17050000 && !b.walk(d.msiPage-4096) && !b.walk(d.msiPage+4096));
    uint64_t ignored=0;
    assert(!d.tables.translateRW(d.msiPage,ignored));
    CanoeS1::Mapping leases[64]{};
    const unsigned initial=b.drains;
    for(unsigned t=0;t<64;t++){
        CanoePool::Scatter sg;
        for(unsigned j=0;j<28;j++)assert(sg.append(0x234000000ull+t*0x40000+j*8192,b.base));
        assert(d.map(b,sg,leases[t])==CanoeIova::Mapped);
        for(unsigned j=0;j<28;j++)assert(b.walk(leases[t].lease.bus+j*4096)==sg.pa[j]);
    }
    assert(d.used==~0ull && !b.walk(d.client+CanoeIova::wideBytes));
    assert(initial && b.drains==initial);
    CanoePool::Scatter clash;CanoeS1::Mapping blocked;
    assert(clash.append(0x234000000ull+63*0x40000+27*8192,b.base));
    assert(d.map(b,clash,blocked)==CanoeIova::Unavailable);
    assert(d.release(b,leases[0],true));
    assert(d.map(b,clash,blocked)==CanoeIova::Unavailable && !b.walk(d.client));
    for(unsigned t=64;--t;){
        assert(d.release(b,leases[t],true));
        assert(!b.walk(leases[t].lease.bus));
    }
    assert(d.stats[3]==1792 && d.stats[4]==64 && !d.used);
    assert(b.drains==initial+64);
    assert(d.map(b,clash,blocked)==CanoeIova::Mapped && b.walk(d.client)==clash.pa[0]);
    assert(d.release(b,blocked,true) && !b.walk(d.client) && b.drains==initial+65);
    for(unsigned mode=0;mode<=8;mode++){
        Board f;
        assert(f.prepare() && f.d.activate(f));
        auto &s=f.d;
        CanoePool::Scatter left{},right{};
        // Include two high bits, cross a live bitmap word and exercise
        // disjoint, noncontiguous pages with colliding low address bits.
        for(unsigned i=0;i<28;i++){
            assert(left.append(0x234000000ull+i*8192,f.base));
            assert(right.append(0x334000000ull+i*8192,f.base));
        }
        CanoeS1::Mapping a{},c{};
        auto start=f.drains;
        if(mode==1)right.pa[27]=left.pa[0];
        if(mode==2)s.used=~(1ull<<63);
        if(mode==3)f.cb[8]^=4096;
        if(mode==4)f.cb[12]^=4;
        auto result=s.map(f,left,a,&right,&c);
        if(mode==1 || mode==2){
            assert(result==CanoeIova::Unavailable && !a.lease.bus && !c.lease.bus);
            assert(!f.walk(s.client) && f.drains==start+unsigned(mode==1));
            assert(s.phase()==s.Live && s.used==(mode==1?0:~(1ull<<63)));
            continue;
        }
        if(mode==3 || mode==4){
            assert(result==CanoeIova::Quarantined && s.phase()==s.Isolated);
            continue;
        }
        assert(result==CanoeIova::Mapped && f.drains==start && s.used==3);
        assert(f.walk(a.lease.bus)==left.pa[0] && f.walk(c.lease.bus+27*4096)==right.pa[27]);
        if(mode==5)f.timeout=true;
        if(mode==6)c.lease.generation++;
        if(mode==7)f.lost=true;
        bool ok=s.release(f,a,mode!=8,&c);
        if(!mode){
            assert(ok && f.drains==start+1 && !s.used && !f.walk(a.lease.bus) && !f.walk(c.lease.bus));
            assert(s.stats[3]==56 && s.stats[4]==2);
        }else{
            assert(!ok && s.phase()==s.Isolated && s.used==3 && !s.stats[4]);
            assert(s.map(f,left,a)==CanoeIova::Quarantined);
            if(mode==8)assert(f.walk(a.lease.bus) && f.walk(c.lease.bus) && f.drains==start);
        }
    }
    {
        Board f;CanoeS1::Mapping m;
        assert(f.prepare() && f.d.activate(f));
        f.lost=true;
        assert(f.d.map(f,clash,m)==CanoeIova::Quarantined && f.d.phase()==d.Isolated);
    }
    assert(b.walk(d.msiBus)==0x17050000 && !b.walk(CanoeIts::translator));
    for(unsigned fail=0;fail<3;fail++){
        Board f;
        assert(f.prepare() && f.d.activate(f));
        if(!fail)f.cb[0x38/4]^=1;
        if(fail==1)*f.d.msiLeaf=1;
        if(fail==2)f.timeout=true;
        assert(!f.d.installMsi(f));
        if(fail==2)assert(f.d.phase()==d.Isolated && f.d.stats[1]==17);
        else assert(f.d.phase()==d.Live && *f.d.msiLeaf==fail);
    }
    for(unsigned j=0;j<d.tableCount;j++){
        CanoePool::Scatter sg;CanoeS1::Mapping m;
        assert(sg.append(b.root+j*4096,b.base));
        assert(d.map(b,sg,m)==CanoeIova::Unavailable);
    }
    for(unsigned i=0;i<8;i++){
        Board f;
        assert(f.prepare());
        if(i==0)f.busy=true;
        if(i==1)f.lost=true;
        if(i==2)f.gr[0]=0;
        if(i==3)f.ignore=true;
        if(i==4)f.timeout=true;
        bool ok=f.d.activate(f);
        if(i<2){assert(!ok && !f.writes);continue;}
        if(i==2){assert(ok && !f.writes && f.d.phase()==d.Off);continue;}
        if(i==3){
            assert(ok && f.d.phase()==d.Restored && f.cb[0]==d.original && !f.cb[12]);
            assert(f.cb[8]==0x86000000 && f.cb[11]==1 && f.cb[14]==0x55 && f.cb[15]==0x66);
            continue;
        }
        if(i==4){assert(!ok && f.d.phase()==d.Isolated);continue;}
        assert(ok);
        CanoePool::Scatter sg;CanoeS1::Mapping m;
        assert(sg.append(0x270000000ull,f.base) && f.d.map(f,sg,m)==CanoeIova::Mapped);
        if(i==5)f.cb[22]|=2;
        if(i==6)f.timeout=true;
        assert(!f.d.release(f,m,i!=7) && f.d.phase()==d.Isolated);
    }
    puts("UFS S1: independent walk, exit-page hole, 1792 dynamic pages, rollback, lost owner, FSR/TLB/CQ isolation OK");
}
