"""Two real ring pumps, real pool and lease against a delayed mock controller."""
from pathlib import Path
import tempfile,subprocess
here=Path(__file__).resolve().parent
display=here.parent/'display'
prefix=(here/'test-canoe-dispatch.py').read_text().split("code=r'''")[1].split('void *ctx;')[0]
mock=(here/'test-canoe-mcq.cpp').read_text().split('struct Feed {')[0]
dispatch=(display/'canoe_dispatch.inc').read_text()
lane=(display/'canoe_parallel.inc').read_text().replace('__asm__ volatile("mrs %0, mpidr_el1":"=r"(mpidr));','mpidr=(4+q)<<8;')
entry=(display/'batch.inc').read_text()
lease=entry[entry.index('static bool hesRingsActive;'):entry.index('static unsigned diskBase,readLimit')]
code=prefix+mock+'\n#define HES_UFS_WIDE 1\n#ifdef HES_UFS_WIDE\n'+lease+r'''
#include <atomic>
constexpr int THREAD_CALL_PRIORITY_KERNEL=1;
thread peer;
void *ctx;
thread_call_t aux;
thread_call_t thread_call_allocate_with_priority(thread_call_t cb,void *p,int priority){
    if(ctx){assert(priority==THREAD_CALL_PRIORITY_KERNEL);aux=cb;}
    else assert(priority==THREAD_CALL_PRIORITY_KERNEL_HIGH);
    ctx=p;return cb;
}
void thread_call_enter(thread_call_t cb){if(cb==aux){
    if(peer.joinable())peer.detach();
    peer=thread(cb,ctx,nullptr);
}}
unsigned hesGrPage;
struct {
    unsigned load(unsigned){return 0;}
    uint64_t routeTicks;
    bool rootRead;
    unsigned shorts,sleeps;
    uintptr_t buf;
} diskIO;
atomic<unsigned> submitted{16},stall{2},parked{2};
atomic<bool> slowStarted,fastServed,exclusiveWaiting,exclusiveDone;
struct {unsigned report;struct {unsigned stage,detail;} its;} hesIts;
struct Device:StreamMock{
    inline static thread_local unsigned snapshotPage=~0u;
    atomic<unsigned> snapshotLoads{0};
    unsigned snapshotRead(unsigned a){
        if(snapshotPage==~0u)snapshotPage=a>>12;
        assert(snapshotPage==(a>>12));
        ++snapshotLoads;
        return rd(a);
    }
    void snapshotEnd(){assert(snapshotPage!=~0u);snapshotPage=~0u;}
    bool esiReady=false;
    CanoeMcq engine;
    IOLock wake,*signal=&wake;
    bool interrupts=true,split=false;
    unsigned misses=0,queueTimeouts[2]{};
    mutex mmio;
    void start(){
        reg[1]=0x8000f;engine.macDepth=16;
        engine.extraMem=extra;engine.extraBus=0x123450000ull;
        assert(engine.start(*this) && (rd(0x380)&0x1ff00)==0xf00);
        assert(engine.rings==10 && rd(engine.cfg+128+8)==1);
        diskIO.buf=uintptr_t(ram);
    }
    void publish(){}
    void prepareEsi(){}
    template<class F>bool transact(F fn){return fn();}
    template<class F>bool stream(F &){assert(false);return false;}
    void syncData(unsigned off,unsigned len){lock_guard<mutex> l(mmio);StreamMock::syncData(off,len);}
    bool held(){return true;}
    bool current(){return true;}
    unsigned rd(unsigned a){lock_guard<mutex> l(mmio);return Mock::rd(a);}
    void wr(unsigned a,unsigned v){lock_guard<mutex> l(mmio);StreamMock::wr(a,v);}
    void waitQueue(unsigned q,unsigned,unsigned,bool){
        // The mock schedules the coordinator once per round. Keep CQ1
        // pending until all sixteen submitters belong to this same round.
        if(stall==q){parked=q;while(stall==q)this_thread::yield();}
        if(q)while(submitted<16)this_thread::yield();
        if(!bad && !q){
            slowStarted=true;
            while(!fastServed || !exclusiveWaiting)this_thread::yield();
            assert(!exclusiveDone);
        }
        lock_guard<mutex> l(mmio);
        unsigned other=0;
        for(unsigned i=0;i<16;i++)if((queue[i]&1)!=q)other|=1u<<i;
        unsigned saved=inflight&other;
        inflight&=~other;
        while(inflight)complete();
        inflight|=saved;
    }
} canoeIO;
''' +dispatch.replace('#include "canoe_parallel.inc"',lane)+r'''
int main(){
    auto &s=dispatchIO;s.start();
    assert(canoeIO.engine.drained(canoeIO) && canoeIO.engine.drained(canoeIO,false));
    unsigned full=canoeIO.snapshotLoads;
    assert(full==336);
    assert(!hesWideWait(s.pool.slots) && hesWideSubmit(61049087,2)==s.pool.slots);
    // One client can drive both rings. Hold the table until data arrives.
    for(unsigned i=0;i<32;i++){
        slowStarted=fastServed=exclusiveDone=false;exclusiveWaiting=true;
        unsigned a=hesWideSubmit(61774592+4*i,4);
        unsigned b=hesWideSubmit(57510656+28*i,28);
        assert(a<4 && b<4 && a!=b);
        thread worker([&]{s.worker(ctx,nullptr);});
        auto data=hesWideWait(b);
        assert(data && *reinterpret_cast<const unsigned *>(data)==57510656+28*i);
        fastServed=true;
        auto digest=hesWideWait(a);
        assert(digest && *reinterpret_cast<const unsigned *>(digest)==61774592+4*i);
        hesWideRelease(a);hesWideRelease(b);
        worker.join();peer.join();
        assert(!s.running && !hesRingsActive && !s.pool.failed);
    }
    assert(hesTableReads==32 && storageReads==1024);
    puts("Single reader with delayed table and concurrent payload, 32 pairs OK");
    fastServed=exclusiveWaiting=true;
    unsigned right=0,left=hesWidePair(57510656,28,&right);
    s.worker(ctx,nullptr);
    assert(!peer.joinable() && s.pool.job[left].second==right);
    assert(*reinterpret_cast<const unsigned *>(hesWideWait(left))==57510656);
    hesWideRelease(left);
    assert(*reinterpret_cast<const unsigned *>(hesWideWait(right))==57510684);
    hesWideRelease(right);
    assert(storageReads==1080);
    puts("Two independent borrowers, one 56-page READ(10), both PRDs OK");
    for(unsigned delayed=0;delayed<2;++delayed){
        parked=2;stall=delayed;
        unsigned ids[]={hesWideSubmit(57510656,1),hesWideSubmit(57510664,1)};
        thread worker([&]{s.worker(ctx,nullptr);});
        assert(hesWideWait(ids[1-delayed]));
        for(;;){
            lock_guard<mutex> lock(s.gate->lock);
            if(parked==delayed && (delayed?s.waiting:s.acceptPeer))break;
        }
        unsigned late=hesWideSubmit(57510672,1);
        assert(*reinterpret_cast<const unsigned *>(hesWideWait(late))==57510672);
        assert(canoeIO.queue[late]==1-delayed);
        stall=2;
        worker.join();peer.join();
        assert(hesWideWait(ids[delayed]));
        hesWideRelease(late);
        for(auto id:ids)hesWideRelease(id);
    }
    puts("Late read finishes on either idle ring before stalled peer returns OK");
    for(unsigned run=0;run<128;run++){
        fastServed=exclusiveWaiting=true;
        canoeIO.snapshotLoads=0;
        unsigned id=hesWideSubmit(57510656+run,1);
        assert(id<16 && s.running);
        s.worker(ctx,nullptr);
        assert(canoeIO.snapshotLoads==60);
        assert(!s.running && !hesRingsActive && !peer.joinable());
        auto page=hesWideWait(id);
        assert(page && *reinterpret_cast<const unsigned *>(page)==57510656+run);
        hesWideRelease(id);
    }
    puts("128 idle-to-active transitions without peer or stale completion OK");
    printf("Single-read MCQ snapshots %u -> %u registers, 10 queues configured\n",full,unsigned(canoeIO.snapshotLoads));
    for(unsigned round=0;round<50;round++){
        slowStarted=fastServed=exclusiveWaiting=exclusiveDone=false;
        submitted=0;
        unsigned old=s.served[1];
        thread clients[16];
        canoeIO.bad=round==49?4:0;
        for(unsigned i=0;i<16;i++)clients[i]=thread([&,i]{
            if(round%2==0 && i)while(!slowStarted)this_thread::yield();
            unsigned id=16,lba=57510656+i*8+round*128;
            id=hesWideSubmit(lba,1+i%7);
            assert(id<16);
            ++submitted;
            auto p=hesWideWait(id);
            if(canoeIO.bad){assert(!p);return;}
            assert(p && *reinterpret_cast<const unsigned *>(p)==lba);
            if(__atomic_load_n(&s.served[1],__ATOMIC_RELAXED)>old)fastServed=true;
            hesWideRelease(id);
        });
        for(;;){lock_guard<mutex> l(s.gate->lock);if(s.pool.n==(round%2==0?1u:16u))break;}
        thread usb([&]{
            if(canoeIO.bad)return;
            while(!slowStarted)this_thread::yield();
            IOLockLock(diskLock);assert(hesRingsActive);exclusiveWaiting=true;IOLockUnlock(diskLock);
            hesDiskEnter();assert(!hesRingsActive && !canoeIO.inflight);
            exclusiveDone=true;IOLockUnlock(diskLock);
        });
        s.worker(ctx,nullptr);
        peer.join();usb.join();
        for(auto &t:clients)t.join();
        assert(!s.running && !hesRingsActive);
        if(canoeIO.bad)assert(storageFail && s.pool.failed);
        else assert(exclusiveDone && !storageFail && !s.pool.failed);
    }
    assert(canoeIO.engine.pollCompleted && canoeIO.usedQueues==1023 && canoeIO.engine.completedMask==1023);
    assert(s.cores[0]==16 && s.cores[1]==32 && s.served[0]+s.served[1]==983);
    puts("Parallel CQ delivery, late peer, delayed SQ0, USB exclusion, 784 reads and error wakeup OK");
}
'''
def exercise(source, runs=((),)):
    with tempfile.TemporaryDirectory() as d:
        subprocess.run(['clang++','-std=c++17','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',
                        '-fno-sanitize-recover=all','-pthread','-I',str(here),'-x','c++','-','-o',d+'/test'],
                       input=source,text=True,check=True)
        for run in runs:
            subprocess.run([d+'/test',*run],timeout=15,check=True)
if __name__=='__main__':
    exercise(code)
