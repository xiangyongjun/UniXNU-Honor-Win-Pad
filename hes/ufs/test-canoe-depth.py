"""Replay the real dispatcher at the Stock-117 MAC with independent S1 walks."""
from pathlib import Path
import runpy

here=Path(__file__).resolve().parent
harness=runpy.run_path(str(here/'test-canoe-parallel.py'))
board=(here/'test-canoe-s1.cpp').read_text().split('int main()')[0]
entry=(here.parent/'display/canoe_io.inc').read_text()
take=entry[entry.index('    bool takeDomain()'):entry.index('#endif',entry.index('    bool takeDomain()'))]
driver=harness['dispatch'].replace('#include "canoe_parallel.inc"',harness['lane'])
source='#define HES_UFS_S1 1\n'+harness['code'].split('struct Device:StreamMock')[0]+board+r'''
struct TestDomain:Board {
    CanoeS1 &s1=d;
    bool attached(){return d.phase()==d.Live;}
} hesUfsDomain;
constexpr bool hesGenericDMA=true;
struct Device:StreamMock {
    CanoeMcq engine;
    bool esiReady=false,interrupts=true,split=false;
    unsigned misses=0,queueTimeouts[2]{};
    IOLock wake,*signal=&wake;
    unsigned requested=64,available=10,expected=0,posted=0,commands=0;
    bool pairs=false,reverse=false;
    uint64_t tags=0,cmd[64]{};
    unsigned queues[64]{};
    bool corrupt=false;
    unsigned *firstFault=nullptr;
    mutex mmio;
    condition_variable ready;
    bool held(){return !hesUfsDomain.attached() || hesUfsDomain.d.current(hesUfsDomain);}
    bool current(){return held();}
''' + take + r'''
    void start(){
        assert(hesUfsDomain.prepare());
        reg[1]=0x80000|(available-1);
        engine.macDepth=requested;
        if(available>2){engine.extraMem=extra;engine.extraBus=hesUfsDomain.extension;}
        assert(engine.start(*this) && engine.drained(*this));
        assert(hesUfsDomain.attached());
        expected=min(requested,available==2?16u:available*15);
        assert(engine.macDepth==expected && ((rd(0x380)>>8)&511)==expected-1);
        assert(engine.rings==available);
        assert(hesUfsDomain.d.installMsi(hesUfsDomain));
    }
    void publish(){}
    void prepareEsi(){}
    template<class F>bool transact(F fn){return fn();}
    template<class F>bool stream(F &){assert(false);return false;}
    void syncData(unsigned off,unsigned n){
        assert(off+n<=CanoePool::bytes+engine.extraBytes);
        if(off>=CanoePool::bytes)assert(available>2);
    }
    unsigned rd(unsigned a){lock_guard<mutex> l(mmio);return Mock::rd(a);}
    unsigned snapshotRead(unsigned a){return rd(a);}
    void snapshotEnd(){}
    unsigned *commandAt(uint64_t addr){
        if(addr<base+4096){assert(addr>=base);return ram+(addr-base)/4;}
        assert(addr>=engine.extraBus+engine.highUcd && addr+128<=engine.extraBus+engine.extraBytes);
        return extra+(addr-engine.extraBus)/4;
    }
    void wr(unsigned a,unsigned v){
        lock_guard<mutex> l(mmio);
        if(a<0x21000 || a>=0x21a00 || (a&255)!=4){Mock::wr(a,v);return;}
        auto &d=hesUfsDomain;
        unsigned b=a-4,q=(b-0x21000)/256;
        assert(q<engine.rings && v==((Mock::rd(b)+32)&511));
        auto sq=ring(engine.sq(q))+Mock::rd(b)/4;
        uint64_t addr=uint64_t(sq[5])<<32|sq[4];
        auto c=commandAt(addr);
        unsigned id=c[0]>>24;
        assert(id<expected && !(tags&(1ull<<id)));
        unsigned index=expected-id-1;
        assert(index<commands);
        unsigned prds=pairs && index<expected/2 ? 2:1;
        assert(addr==engine.bus(base,engine.ucd(id)) && !c[8] && sq[7]==0x180000+prds);
        assert(d.walk(addr)==(id<16?base:d.extension+((addr-engine.extraBus)&~4095ull)));
        assert(__builtin_bswap32(c[3])==prds*28*4096);
        auto p=reinterpret_cast<unsigned char *>(c);
        unsigned lba=0;
        for(unsigned i=18;i<22;i++)lba=lba*256+p[i];
        assert(p[16]==0x28 && lba==57510656+index*64 && !p[23] && p[24]==28*prds);
        for(unsigned j=0;j<prds;j++){
            auto range=c+24+j*4;
            uint64_t dest=uint64_t(range[1])<<32|range[0];
            unsigned lease=prds==2 && (j!=reverse)?expected-index-1:index;
            assert(dest==d.s1.client+lease*28*4096 && !range[2] && range[3]+1==28*4096);
            for(unsigned i=0;i<28;i++)
                assert(d.walk(dest+i*4096)==0x240000000ull+lease*0x40000+i*8192);
        }
        if(prds==1)assert(!(c[28]|c[29]|c[30]|c[31]));
        tags|=1ull<<id;queues[id]=q;cmd[id]=addr;
        reg[b/4]=reg[a/4]=v;
        if(++posted==commands)ready.notify_all();
    }
    void waitQueue(unsigned lane,unsigned,unsigned,bool){
        unique_lock<mutex> l(mmio);
        assert(ready.wait_for(l,chrono::seconds(2),[&]{return posted==commands;}));
        if(lane && firstFault){
            // Force SQ1 to observe SQ0's failure with a command in flight.
            // Its own cancellation must not replace the original CQ fault.
            l.unlock();
            while(!__atomic_load_n(firstFault,__ATOMIC_ACQUIRE))this_thread::yield();
            return;
        }
        // No CQE is visible until all tags are in flight. Complete one
        // lane in reverse submission order without touching the other.
        for(unsigned id=0;id<expected;id++){
            if(!(tags&(1ull<<id)) || (queues[id]&1)!=lane)continue;
            unsigned q=queues[id],b=engine.op(q),tail=Mock::rd(b+132);
            auto e=ring(engine.cq(q))+tail/4;
            auto c=commandAt(cmd[id]);
            e[0]=unsigned(cmd[id])|q;e[1]=unsigned(cmd[id]>>32);e[4]=0;
            if(corrupt && id==63)e[1]^=1;
            c[8]=0x21|(id<<24);
            reg[(b+132)/4]=(tail+32)&511;
            reg[(b+192)/4]=1;reg[8]|=engine.event;
            tags&=~(1ull<<id);
        }
    }
} canoeIO;
''' + driver + r'''
int main(int argc,char **argv){
    auto &s=dispatchIO;
    auto &io=canoeIO;
    auto &d=hesUfsDomain;
    io.requested=unsigned(atoi(argv[1]));
    io.available=unsigned(atoi(argv[2]));
    io.corrupt=argc>3;
    if(argc>4)io.firstFault=&s.stop;
    s.start();
    assert(io.expected==s.pool.clientSlots);
    unsigned total=0;
    for(unsigned round=0;round<64;round++){
        CanoeS1::Mapping lease[64];
        io.posted=0;
        for(unsigned i=0;i<io.expected;i++){
            CanoePool::Scatter sg;
            for(unsigned j=0;j<28;j++)assert(sg.append(0x240000000ull+i*0x40000+j*8192,io.base));
            assert(d.d.map(d,sg,lease[i])==CanoeIova::Mapped);
        }
        io.pairs=round%2 || io.corrupt;
        io.reverse=round%4>=2;
        io.commands=io.pairs?(io.expected+1)/2:io.expected;
        total+=io.commands;
        for(unsigned i=0;i<io.commands;i++){
            bool pair=io.pairs && i<io.expected/2;
            unsigned first=pair && io.reverse?io.expected-i-1:i;
            unsigned last=io.expected-first-1;
            auto id=hesQueueRead(57510656+i*64,28,false,nullptr,lease[first].lease.bus,
                                 nullptr,pair?lease[last].lease.bus:0);
            assert(id==io.expected-1-i);
        }
        if(!io.pairs)assert(hesQueueRead(57510656,1,false,nullptr,lease[0].lease.bus)==s.pool.slots);
        s.worker(ctx,nullptr);
        assert(peer.joinable());peer.join();
        hesDiskEnter();assert(!hesRingsActive);IOLockUnlock(diskLock);
        if(io.corrupt){
            if(io.firstFault)assert(s.lanes[0].state.failed==13 && s.lanes[1].state.failed==10);
            assert(storageFail && io.engine.failed==13 && s.pool.failed && !hesWaitSlot(63,true));
            puts("Corrupt high UCD completion was not delivered");return 0;
        }
        assert(!s.running && !s.pool.failed && !io.tags && !io.engine.failed);
        assert(io.engine.peak==io.expected && io.engine.completed==total);
        assert(storageReads==(round+1)*io.expected*28);
        for(unsigned i=0;i<io.commands;i++){
            unsigned id=io.expected-i-1;
            bool pair=io.pairs && i<io.expected/2;
            unsigned first=pair && io.reverse?io.expected-i-1:i;
            unsigned last=io.expected-first-1;
            assert(hesWaitSlot(id,true) && d.d.release(d,lease[first],true,pair?&lease[last]:nullptr));
            hesWideRelease(id);
        }
        assert(!d.d.used && d.walk(d.s1.msiBus)==0x17050000);
    }
    assert(io.engine.completedMask==((1u<<io.engine.rings)-1));
    assert(d.d.stats[3]==64*io.expected*28 && d.d.stats[4]==64*io.expected);
    printf("requested=%u rings=%u readback=%u peak=%u reverse completions=%u S1 pages=%u OK\n",
        io.requested,io.engine.rings,io.expected,io.engine.peak,io.engine.completed,d.d.stats[3]);
}
'''
harness['exercise'](source,[('64','10'),('17','6'),('31','8'),('63','10'),
                            ('64','4'),('64','2'),('64','10','bad'),('64','10','bad','cancel')])
