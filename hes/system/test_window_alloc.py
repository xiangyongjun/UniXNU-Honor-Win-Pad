"""Exercise actual table/stream allocation and teardown under memory pressure."""
from pathlib import Path
import tempfile, subprocess
src = Path(__file__).with_name('HesWindow.cpp').read_text()
alloc = src[src.index('    unsigned groups='):src.index('    online_ = true;')]
free = src[src.index('    if(scratch_)IOFree'):src.index('    IOBlockStorageDevice::free();')]
fields = src[src.index('    unsigned char *tables_'):src.index('    bool online_')]
mock = r'''
#include <cassert>
#include <cstdlib>
#include <map>
#include <atomic>
#include <mutex>
#include <thread>
#include <vector>
static std::map<void*,size_t> live;
static std::mutex guard;
static unsigned created;
static size_t limit;
void *IOMalloc(size_t bytes){
    if(bytes>limit)return nullptr;
    std::lock_guard<std::mutex> lock(guard);
    ++created;
    auto p=malloc(bytes);
    assert(p && live.emplace(p,bytes).second);
    return p;
}
void IOFree(void *p,size_t n){
    std::lock_guard<std::mutex> lock(guard);
    assert(live.at(p)==n);
    live.erase(p);
    free(p);
}
struct Window {
    struct {unsigned first,limit;} spec_;
    bool cacheLock_=true;
    FIELDS
    bool allocate(){
        ALLOC
        return true;
    }
    ~Window(){ RELEASE }
};
int main(){
    for(unsigned groups:{26u,1391u,6911u}){
        for(unsigned kb:{0u,127u,128u,448u,1024u,1792u,4096u,16384u}){
            limit=kb*1024;
            {
                Window w{{0,groups*512}};
                bool ok=w.allocate();
                assert(ok==(kb>=128));
                if(ok){
                    unsigned want=groups<1024?groups:1024;
                    for(unsigned fallback:{256u,64u,8u})
                        if(want*16>kb && want>fallback)want=fallback;
                    assert(w.slots_==want && w.tables_);
                    const unsigned size=w.capacity_*4;
                    assert(bool(w.ahead_)==(kb>=8*size));
                    assert(w.streamCount_==(kb>=32*size?32:8));
                }
            }
            assert(live.empty());
        }
    }
#ifdef HES_UFS_WIDE
    {
        limit=4096*1024;
        Window w{{0,26*512}};
        assert(w.allocate() && w.scratchMask_==~0u);
        const unsigned pages=w.capacity_;
        unsigned tokens[33]={};
        unsigned char *slots[33]={};
        slots[0]=w.acquireScratch(pages,tokens[0]);
        assert(slots[0]==w.scratch_ && tokens[0]==1);
        limit=0;
        assert(!w.acquireScratch(pages,tokens[1]) && !tokens[1] && w.scratchBusy_==1);
        limit=4096*1024;
        for(unsigned n=1;n<33;++n){
            slots[n]=w.acquireScratch(pages,tokens[n]);
            assert(slots[n] && tokens[n]==(n==32?0:1u<<n));
            for(unsigned j=0;j<n;j++)assert(slots[j]!=slots[n]);
        }
        for(unsigned n=0;n<33;++n)w.releaseScratch(slots[n],pages,tokens[n]);
        assert(!w.scratchBusy_);
        const unsigned before=created;
        std::atomic<unsigned> owners[32]{};
        std::vector<std::thread> readers;
        for(unsigned n=1;n<=32;++n)readers.emplace_back([&,n]{
            for(unsigned round=0;round<500;round++){
                unsigned token=0;
                auto p=w.acquireScratch(pages,token);
                assert(token && p==slots[__builtin_ctz(token)]);
                auto &owner=owners[__builtin_ctz(token)];
                assert(!owner.exchange(n));
                p[0]=n;p[pages*4096-1]=n;
                if(!(round&31))std::this_thread::yield();
                assert(p[0]==n && p[pages*4096-1]==n && owner.exchange(0)==n);
                w.releaseScratch(p,pages,token);
            }
        });
        for(auto &t:readers)t.join();
        assert(!w.scratchBusy_ && created==before);
    }
    assert(live.empty());
#endif
}
'''
with tempfile.TemporaryDirectory() as d:
    exe = Path(d)/'window-alloc'
    for flags in ([],['-DHES_UFS_WIDE']):
        subprocess.run(['xcrun','clang++',*flags,'-std=c++17','-fsanitize=address,undefined',
                    '-x','c++','-','-o',exe], text=True, check=True,
                   input=mock.replace('FIELDS',fields).replace('ALLOC',alloc).replace('~Window(){ RELEASE }','~Window(){ '+free+' }'))
        subprocess.run([exe],check=True)
print('48 allocation/teardown scenarios, saturation, failed allocation and 16000 concurrent scratch leases OK')
