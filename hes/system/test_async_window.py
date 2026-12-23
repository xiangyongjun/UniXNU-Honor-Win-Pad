"""Exercise actual async entry and completion lifetime with delayed, reordered jobs."""
from pathlib import Path
import tempfile,subprocess
src=Path(__file__).with_name('HesWindow.cpp').read_text()
code=r'''
#include <cassert>
#include <cstdint>
#include <vector>
using UInt64=uint64_t;
using IOReturn=int;
using thread_call_param_t=void*;
struct IOStorageAttributes {int priority;};
enum {kIOStoragePriorityDefault=127,kIOStoragePriorityLow=191,THREAD_CALL_PRIORITY_USER=2,THREAD_CALL_PRIORITY_LOW=3};
enum {kIOReturnSuccess,kIOReturnBadArgument,kIOReturnNotReady,kIOReturnNotWritable,kIODirectionIn};
struct IOStorageCompletion {void* target;void* parameter;void (*action)(void*,void*,int,UInt64);};
struct Ref {int refs=1;void retain(){++refs;}void release(){assert(--refs);}};
struct IOMemoryDescriptor:Ref {unsigned getLength(){return 4096;}int getDirection(){return kIODirectionIn;}};
struct HesWindow:Ref {
    UInt64 capacityBlks_=200;bool online_=true;
    int doAsyncReadWrite(IOMemoryDescriptor*,UInt64,UInt64,IOStorageAttributes*,IOStorageCompletion*);
    int runRead(IOMemoryDescriptor*,UInt64 block,UInt64 n,void*,IOStorageCompletion*c){
        if(!online_)return kIOReturnNotReady;
        assert(block==uintptr_t(c->parameter));
        c->action(c->target,c->parameter,0,512*n);return 0;
    }
};
struct Call {void (*cb)(void*,void*);void *p;};
using thread_call_t=Call*;
static Call calls[192];int expectedGroup=1;unsigned nextCall=0;
std::vector<Call*> queue;
constexpr int THREAD_CALL_PRIORITY_KERNEL=1;
thread_call_t thread_call_allocate_with_priority(void (*cb)(void*,void*),void *p,int pri){assert(pri==expectedGroup);
    assert(nextCall<192);calls[nextCall]={cb,p};return &calls[nextCall++];
}
void thread_call_enter(Call *c){queue.push_back(c);}
unsigned hesWideLimit(){return 28;}
''' + src[src.index('extern "C" { unsigned hesReadClasses'):src.index('#else\n#define runRead')] + r'''
int done=0,failures=0;
void finish(void*,void*,int rc,UInt64 n){
    assert(rc ? rc==kIOReturnNotReady && !n:n==4096);
    ++done;if(rc)++failures;
}
int main(){
    HesWindow w;IOMemoryDescriptor buf;
    IOStorageCompletion c{nullptr,nullptr,finish};
    for(unsigned i=0;i<65;i++){
        c.parameter=(void*)(uintptr_t)i;
        assert(!w.doAsyncReadWrite(&buf,i,8,nullptr,&c));
    }
    assert(done==1 && queue.size()==64 && w.refs==65 && buf.refs==65);
    c.action=nullptr;
    while(!queue.empty()){
        Call *c=queue.back();queue.pop_back();w.online_=!queue.empty();
        c->cb(c->p,nullptr);
    }
    assert(done==65 && failures==1 && w.refs==1 && buf.refs==1);
    w.online_=true;
    for(int p:{128,192,255,0,127}){
        IOStorageAttributes attr{p};expectedGroup=p>191?3:p>127?2:1;
        c.action=finish;c.parameter=nullptr;
        assert(!w.doAsyncReadWrite(&buf,0,8,&attr,&c));
        Call *item=queue.back();queue.pop_back();item->cb(item->p,nullptr);
    }
    assert(done==70 && nextCall==66);
    assert(hesReadClasses[0]==66 && hesReadClasses[1]==1 && hesReadClasses[2]==2);
    for(auto &task:hesReadTasks)assert(!task.busy);
}
'''
with tempfile.TemporaryDirectory() as d:
    subprocess.run(['clang++','-std=c++17','-fsanitize=address,undefined','-x','c++','-','-o',d+'/async'],input=code,text=True,check=True)
    subprocess.run([d+'/async'],check=True)
print('Async completion copy, reversed order, offline, full queue and retain/release OK')
