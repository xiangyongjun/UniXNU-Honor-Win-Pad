"""Drive the actual two-request dispatcher from four contending reader threads."""
from pathlib import Path
import subprocess,tempfile
here=Path(__file__).resolve().parent
code=r'''
#include "canoe_mcq.h"
#include <mutex>
#include <condition_variable>
#include <thread>
#include <cassert>
#include <chrono>
#include <cstdio>
using namespace std;
struct IOLock {mutex lock;condition_variable cv;};
IOLock disk;
auto *diskLock=&disk;
IOLock *IOLockAlloc(){static IOLock g;return &g;}
void IOLockLock(IOLock *l){l->lock.lock();}
void IOLockUnlock(IOLock *l){l->lock.unlock();}
void IOLockSleep(IOLock*l,void*,int){
    unique_lock<mutex> guard(l->lock,adopt_lock);
    l->cv.wait(guard);guard.release();
}
static unsigned wakeCalls;
void IOLockWakeup(IOLock*l,void*,bool){__atomic_add_fetch(&wakeCalls,1u,__ATOMIC_RELAXED);l->cv.notify_all();}
using thread_call_param_t=void*;
using thread_call_t=void(*)(void*,void*);
constexpr int THREAD_UNINT=0,THREAD_CALL_PRIORITY_KERNEL_HIGH=4;
unsigned hesTableReads,readLimit=14,storageFail,hesShortPolls,hesSleepPolls,hesReadOps,hesWorstTicks,storageReads,storageLast;
uint64_t hesBusyTicks,hesRouteTicks,hesLockTicks;
uint64_t hesDeviceClock(){return chrono::steady_clock::now().time_since_epoch().count();}
void *ctx;
unsigned starts;
thread_call_t thread_call_allocate_with_priority(thread_call_t cb,void *p,int){ctx=p;return cb;}
void thread_call_enter(thread_call_t){++starts;}
alignas(4096) unsigned char dataArea[524288];
struct {
    uint64_t routeTicks;
    bool rootRead;
    unsigned shorts,sleeps;
    uintptr_t buf=uintptr_t(dataArea);
} diskIO;
struct {
    hesufs::CanoeMcq engine;
    void start(){engine.active=true;}
    void publish(){}
    template<class Feed> bool stream(Feed &feed){
        assert(diskIO.rootRead);
        unsigned ids[4];
        for(auto &id:ids){
            hesufs::CanoePool::Job j;
            id=feed.pop(j);
            assert(id<4 && j.state==hesufs::CanoePool::Active);
            if(j.lba==57510700)return engine.fault(12);
            dataArea[hesufs::CanoePool::offset(id)]=j.lba&255;
        }
        engine.peak=4;engine.pairs+=2;
        for(int i=3;i>=0;--i){
            feed.ready(ids[i]);
            // A reader must be able to consume its data before the next CQE.
            for(;;){
                lock_guard<mutex> g(feed.gate->lock);
                if(feed.pool.job[ids[i]].state==hesufs::CanoePool::Free)break;
            }
        }
        return true;
    }
} canoeIO;
''' + (here.parent/'display/canoe_dispatch.inc').read_text() + r'''
int main(){
    auto &s=dispatchIO;
    s.start();
    // No speculative admission while demand is queued, or if it would
    // leave fewer than two free slots. No foreground exhaustion charge.
    for(unsigned start:{57510656u,61049088u,61761280u}){
        assert(s.pool.sameGroup(start+228,56) && s.pool.sameGroup(start+456,56));
        assert(!s.pool.sameGroup(start+457,56) && !s.pool.sameGroup(start+511,2));
    }
    unsigned a=s.pool.submit(57510656,1);
    assert(hesWideSpare(57510657,28)==s.pool.slots && s.pool.n==1 && s.pool.take()==a);
    unsigned b=s.pool.submit(57510658,1);
    assert(s.pool.take()==b && hesWideSpare(57510659,28)==s.pool.slots);
    s.pool.finish(a,b,true);
    assert(hesWideSpare(57510659,28)==s.pool.slots);
    s.pool.release(a);
    unsigned spec=hesWideSpare(57510659,28);
    assert(spec<4 && s.pool.take()==spec && !s.exhausted);
    s.ready(spec);
    assert(!wakeCalls && hesWideWait(spec));
    storageReads=0;s.pool.release(spec);s.pool.release(b);
    assert(starts==1);s.running=false;starts=0;
    puts("Speculative admission yields to queued reads and reserves two slots OK");
    constexpr uint64_t lo=0x110000000ull,hi=lo+0x54000;
    for(unsigned early=0;early<=1;early++)for(unsigned reverse=0;reverse<=1;reverse++){
        s.pool.clientSlots=1;
        auto a1=reverse?hi:lo,a2=reverse?lo:hi;
        auto send=[&](unsigned lba,unsigned pages){
            return hesQueueRead(lba,pages,false,nullptr,a1,nullptr,a2);
        };
        assert(send(57510656+457,28)==s.pool.slots && send(57510656,27)==s.pool.slots);
        assert(!s.pool.n && !starts);
        unsigned id=send(57510656+456,28);
        assert(starts==1 && id==0 && s.pool.n==1);
        assert(send(57510656,28)==s.pool.slots && s.pool.n==1);
        assert(s.take()==id && !s.pool.n);
        auto &job=s.pool.job[id];
        assert(job.client==a1 && job.client2==a2 && job.extra==28 && job.second==s.pool.slots);
        if(early)s.ready(id);
        thread reader([&]{assert(hesWaitSlot(id,true));});
        if(!early){
            for(;;){
                lock_guard<mutex> g(s.gate->lock);
                if(s.sleeping[id])break;
            }
            assert(!wakeCalls);s.ready(id);
        }
        reader.join();
        assert(storageReads==56 && wakeCalls==unsigned(!early) && !s.sleeping[id]);
        hesWideRelease(id);assert(job.state==s.pool.Free);
        // Reuse the same command tag with a short request and no stale PRD.
        assert(hesQueueRead(57510656,1,false,nullptr,lo)==id && s.take()==id);
        assert(!job.client2 && !job.extra && job.second==s.pool.slots);
        s.ready(id);assert(hesWaitSlot(id,true));hesWideRelease(id);
        s.running=false;starts=wakeCalls=storageReads=s.exhausted=0;
    }
    s.pool.clientSlots=s.pool.staged;
    unsigned one=hesQueueRead(57510656,28,false,nullptr,lo,nullptr,hi);
    assert(s.take()==one && !s.pool.n);
    thread reader([&]{assert(!hesWaitSlot(one,true));});
    for(;;){
        lock_guard<mutex> g(s.gate->lock);
        if(s.sleeping[one])break;
    }
    {
        lock_guard<mutex> g(s.gate->lock);
        s.pool.finish(0,s.pool.slots,false);
        for(auto &job:s.pool.job)IOLockWakeup(s.gate,&job,false);
    }
    reader.join();
    assert(!s.sleeping[one] && s.pool.failed && s.pool.job[one].state==s.pool.Poison);
    s.pool={};wakeCalls=0;
    s.running=false;starts=storageReads=0;
    puts("Two direct PRDs, one tag and wake, early CQE, boundary, reuse and failure OK");
    for(int round=0;round<2;round++){
        thread readers[4];
        for(unsigned k=0;k<4;k++)readers[k]=thread([&,k]{
            unsigned id=~0u;
            unsigned lba=(round?57510700u:57510656u)+k*(1-round);
            auto *data=hesWideRead(lba,28,&id);
            if(round){assert(!data);return;}
            assert(data && *data==(lba&255));
            hesWideRelease(id);
        });
        for(;;){
            lock_guard<mutex> g(s.gate->lock);
            if(s.pool.n==4)break;
        }
        unsigned id=~0u;
        assert(!hesWideRead(57510656,1,&id));
        s.worker(ctx,nullptr);
        for(auto &r:readers)r.join();
        assert(!s.running);
        for(auto asleep:s.sleeping)assert(!asleep);
    }
    assert(starts==2 && storageReads==112 && s.issued==1 && s.stats==1024 && s.paired==2);
    assert(s.pool.failed && storageFail && s.exhausted==2);
    puts("Four concurrent clients, two pairs, saturation and fault wakeups OK");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    subprocess.run(['clang++','-std=c++17','-fsanitize=address,undefined','-pthread','-I',str(here),'-x','c++','-','-o',tmp+'/test'],input=code,text=True,check=True)
    subprocess.run([tmp+'/test'],timeout=10,check=True)
