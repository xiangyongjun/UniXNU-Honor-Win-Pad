"""Run the actual HesWindow read loop against the pinned image with mock IOKit."""
import subprocess, os
import tempfile
from pathlib import Path
from page_hashes import generate

here = Path(__file__).resolve().parent
source = Path(os.environ.get('HES_WINDOW_SOURCE',here/'HesWindow.cpp')).read_text()
start = source.index('{', source.index('IOReturn HesWindow::runRead('))
end = source.index('extern "C" IOService *hes_create_window', start)
loop = source[start:end].split('#undef runRead')[0].replace('tables_+', 'tablesBuffer.data()+')
harness = r'''
#include <CommonCrypto/CommonDigest.h>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "pins.h"
using UInt64 = unsigned long long;
using IOReturn = int;
enum {kIOReturnSuccess,kIOReturnBadArgument,kIOReturnNotReady,kIOReturnNotWritable,
      kIOReturnNoMemory,kIOReturnIOError,kIODirectionIn};
struct Spec {unsigned first,end,table;};
FILE *image;
unsigned hesAheadStats[7];
unsigned limit,integrityFailure,corrupt,fail,reads,hesDemandPages,hesCachePages,hesAheadPages;
unsigned hesReadLimit(){return limit>14?14:limit;}
unsigned allocations;
void *IOMalloc(size_t n){++allocations;return malloc(n);}
void IOFree(void *p,size_t){free(p);}
void IOLockLock(bool &b){assert(!b);b=true;}
void IOLockUnlock(bool &b){assert(b);b=false;}
bool matchesPage(const unsigned char *p,const unsigned char *digest,unsigned n=4096){
    unsigned char out[32];
    CC_SHA256(p,n,out);
    return !memcmp(out,digest,32);
}
void readImage(UInt64 offset,void *p,size_t n){
    assert(!fseeko(image,offset,SEEK_SET));
    assert(fread(p,1,n,image)==n);
}
unsigned lastFirst,lastPages,physical;
bool *cacheHeld;
#include <functional>
std::function<void(unsigned)> duringRead;
bool hesReadPages(unsigned first,unsigned char *dst,unsigned pages){
    assert(pages && pages<=limit && (!cacheHeld || !*cacheHeld));
    if(duringRead)duringRead(first);
    physical+=pages;reads++;lastFirst=first;lastPages=pages;
    if(first==fail)return false;
    readImage(UInt64(first-57510400)*4096,dst,pages*4096);
    if(corrupt>=first && corrupt-first<pages)dst[(corrupt-first)*4096+4095]^=1;
    return true;
}
#ifdef HES_UFS_WIDE
unsigned ceiling=512;
unsigned hesAheadCeiling(){return ceiling;}
unsigned hesWideLimit(){return 28;}
bool outstanding,disablePool;
unsigned char wideBuffer[28*4096],tableBuffer[16384];
unsigned tablePending=0,overlaps=0;
bool tableReady=false;
unsigned char slices[2][28*4096];
bool busy[2]{},ok[2]{};
unsigned dual=0,shortWriteAt=~0u;
unsigned hesWideSubmit(unsigned lba,unsigned pages){
    if(lba<61774592){
        assert(pages==28);
        if(disablePool || (busy[0] && busy[1]))return 16;
        unsigned i=busy[0];
        if(busy[1-i])++dual;
        busy[i]=true;ok[i]=hesReadPages(lba,slices[i],pages);
        return i;
    }
    assert(pages==4);
    if(disablePool || tablePending)return 16;
    tablePending=lba;
    tableReady=hesReadPages(lba,tableBuffer,4);
    return 2;
}
unsigned hesWidePair(unsigned lba,unsigned pages,unsigned *next){
    unsigned first=hesWideSubmit(lba,pages);
    *next=first<16?hesWideSubmit(lba+pages,pages):16;
    return first;
}
const unsigned char *hesWideWait(unsigned id){
    if(id<2){
        assert(busy[id]);
        if(!ok[id]){busy[id]=false;return nullptr;}
        return slices[id];
    }
    assert(id==2 && tablePending);
    if(!tableReady){tablePending=0;return nullptr;}
    return tableBuffer;
}
const unsigned char *hesWideRead(unsigned lba,unsigned pages,unsigned *id){
    if(disablePool || outstanding)return nullptr;
    if(tablePending)++overlaps;
    assert(pages<=28 && pages);
    if(!hesReadPages(lba,wideBuffer,pages))return nullptr;
    *id=3;outstanding=true;
    return wideBuffer;
}
void hesWideRelease(unsigned id){
    if(id<2){assert(busy[id]);busy[id]=false;return;}
    if(id==2){assert(tablePending);tablePending=0;return;}
    assert(id==3 && outstanding);outstanding=false;
}
#endif
struct IOMemoryMap { void release(){} };
struct Buffer;
unsigned clientMode=0,clientCompleted=0,clientWrites=0,clientPairs=0;
int hesWideClient(Buffer *,UInt64,unsigned,unsigned,unsigned char **,IOMemoryMap **);
struct Buffer {
    int complete(int){++clientCompleted;return kIOReturnSuccess;}
    std::vector<unsigned char> data;
    int direction=kIODirectionIn;
    size_t getLength(){return data.size();}
    int getDirection(){return direction;}
    size_t writeBytes(size_t off,const void *p,size_t n){
        if(clientMode)++clientWrites;
        assert(off+n<=data.size());
#ifdef HES_UFS_WIDE
        if(off==shortWriteAt)return 0;
#endif
        memcpy(data.data()+off,p,n);
        return n;
    }
};
int hesWideClient(Buffer *b,UInt64 off,unsigned lba,unsigned n,unsigned char **data,IOMemoryMap **){
    if(!clientMode)return 0;
    assert(off+n*4096<=b->data.size());
    if(n==56){
        ++clientPairs;
        assert((lba-57510656)%512<=456 && !(off&4095));
        if(clientMode==4)n=28; // second hardware tag unavailable
    }
    for(unsigned j=0;j<n;j++){
        auto k=clientMode>=5?n-1-j:j;
        data[j]=b->data.data()+off+k*4096;
        readImage(UInt64(lba-57510400+j)*4096,data[j],4096);
    }
    if(clientMode==2)data[0][0]^=1;
    if((clientMode==3 || clientMode==6) && n==56)data[55][0]^=1;
    return n==56?2:1;
}
struct Completion {
    void *target=nullptr,*parameter=nullptr;
    void (*action)(void*,void*,int,UInt64);
};
#ifdef HES_UFS_WIDE
using thread_call_param_t=void*;
using thread_call_t=void (*)(void*,void*);
thread_call_t hesAheadCall;
unsigned hesAheadBusy;
constexpr unsigned THREAD_CALL_PRIORITY_LOW=3;
void *queued=nullptr;
bool enableAhead=false,spare=true;
thread_call_t thread_call_allocate_with_priority(thread_call_t cb,void*,unsigned pri){
    assert(pri==3);return enableAhead?cb:nullptr;
}
void thread_call_enter1(thread_call_t call,void* arg){
    assert(!queued && call==hesAheadCall);queued=arg;
}
void drainAhead(){
    if(queued){auto w=queued;queued=nullptr;hesAheadCall(nullptr,w);}
    assert(!hesAheadBusy && !queued);
}
unsigned hesWideSpare(unsigned lba,unsigned n){
    if(!spare)return 16;
    assert(n>0 && n<=28 && !busy[0] && !busy[1] && !outstanding && !tablePending);
    busy[0]=true;ok[0]=hesReadPages(lba,slices[0],n);return 0;
}
#endif
struct Window {
    Spec spec_;
    UInt64 capacityBlks_;
    bool online_=true,cacheLock_=false;
    CACHE_FIELDS
    AHEAD_FIELDS
#ifdef HES_UFS_WIDE
    unsigned refs=1;
    void retain(){++refs;}
    void release(){assert(--refs);}
    AHEAD_CODE
#endif
    std::vector<unsigned char> tablesBuffer=std::vector<unsigned char>(sizeof(tag_)/sizeof(tag_[0])*16384);
    int run(Buffer *buffer,UInt64 block,UInt64 nblks,Completion *completion)
    READ_LOOP
};
unsigned calls;
int status;
UInt64 done;
void finish(void*,void*,int code,UInt64 count){calls++;status=code;done=count;}
int main(int argc,char **argv){
    assert(argc==2 && (image=fopen(argv[1],"rb")));
    Completion completion{nullptr,nullptr,finish};
#ifdef HES_UFS_WIDE
    for(unsigned width:{28u})
#else
    for(unsigned width:{8u,12u,14u})
#endif
    for(auto s:{Spec{57510656,61049088,61774592},
        Spec{61049088,61761280,61802240},Spec{61761280,61774592,61807872}}){
        limit=width;
        Window w{s,UInt64(s.end-s.first)*8};
        cacheHeld=&w.cacheLock_;
#ifdef CHECK_SCRATCH
        std::vector<unsigned char> scratch(Window::capacity_*4096);
#endif
        auto check=[&](UInt64 block,unsigned n,int expected=0,unsigned bytes=0){
            Buffer b{std::vector<unsigned char>(n*512,0xa5)};
#ifdef CHECK_SCRATCH
            w.scratch_=scratch.data();
            unsigned oldBusy=w.scratchBusy_, oldAlloc=allocations;
#endif
            unsigned before=calls;
            assert(w.run(&b,block,n,&completion)==0 && calls==before+1 && !w.cacheLock_);
#ifdef CHECK_SCRATCH
            assert(w.scratchBusy_==oldBusy && allocations==oldAlloc+oldBusy);
#endif
            assert(status==expected && done==(expected?bytes:n*512));
            std::vector<unsigned char> ref(n*512,0xa5);
            if(done)readImage(UInt64(s.first-57510400)*4096+block*512,ref.data(),done);
            assert(ref==b.data);
        };
#ifdef CHECK_SCRATCH
        w.scratchBusy_=1;
        check(0,8);
        w.scratchBusy_=0;
        assert(scratch[0]==0);
#endif
        for(unsigned shift=0;shift<8;shift++)for(unsigned n:{1u,8u,65u,96u,193u}){
            check(shift,n);
            check(4096-8+shift,n);
            check(w.capacityBlks_-n-shift,n);
        }
        check(0,1);
#ifdef HES_UFS_WIDE
        unsigned count=clientCompleted;
        clientMode=1;check(128*8,8);
        assert(clientCompleted==count+1 && !clientWrites);
        clientMode=2;
        Buffer damaged{std::vector<unsigned char>(4096,0xa5)};
        assert(!w.run(&damaged,129*8,8,&completion));
        assert(status==kIOReturnIOError && !done && clientCompleted==count+2 && !clientWrites);
        for(auto x:damaged.data)assert(!x);
        unsigned pairsBefore=clientPairs;
        clientMode=1;
        check(228*8,112*8); // crosses an absolute 2 MiB boundary, within the same table
        check(456*8,56*8); // exact end of the table
        assert(clientPairs==pairsBefore+3 && clientCompleted==count+5 && !clientWrites);
        clientMode=4;
        check(160*8,56*8);
        assert(clientPairs==pairsBefore+4 && clientCompleted==count+7 && !clientWrites);
        clientMode=3;
        damaged.data.assign(56*4096,0xa5);
        assert(!w.run(&damaged,160*8,56*8,&completion));
        assert(status==kIOReturnIOError && !done && clientCompleted==count+8 && !clientWrites);
        for(auto x:damaged.data)assert(!x);
        assert(clientPairs==pairsBefore+5);
        clientMode=5;
        assert(!w.run(&damaged,160*8,56*8,&completion));
        assert(status==0 && done==56*4096 && clientCompleted==count+9 && !clientWrites);
        clientMode=6;
        assert(!w.run(&damaged,160*8,56*8,&completion));
        assert(status==kIOReturnIOError && !done && clientCompleted==count+10 && !clientWrites);
        for(auto x:damaged.data)assert(!x);
        clientMode=0;integrityFailure=0;
#endif
        if(w.capacityBlks_>32768){check(32768,1);check(0,1);}
        for(unsigned j=0;j<width;j++){
            corrupt=s.first+j;
            check(0,width*8,kIOReturnIOError);
        }
        corrupt=0;
        fail=s.first+width;
        check(0,width*16,kIOReturnIOError,width*4096);
        fail=0;
        w.tag_[0]=0;
        corrupt=s.table+3;
        check(0,1,kIOReturnIOError);
        assert(!w.tag_[0] && integrityFailure==s.table);
        corrupt=0;
        check(0,1);
        std::vector<unsigned char> cache(32*Window::capacity_*4096);
        w.ahead_=cache.data();
        check(0,8);
        unsigned startReads=reads;
        for(unsigned j=1;j<=width;j++)check(j*8,8);
        assert(reads==startReads+1);
        unsigned prefix=w.streams_[0].start==1 ? 1 : 0;
        cache[prefix*4096]^=1;
        check(16,8,kIOReturnIOError);
        cache[prefix*4096]^=1;
        check(16,8);
        // Last two prefetched pages plus two uncached pages.
        unsigned tail=width-1;
        fail=s.first+tail+2;
        check(tail*8,32,kIOReturnIOError);
        fail=0;
        cache[(tail-2+prefix)*4096]^=1;
        check(tail*8,32,kIOReturnIOError);
        cache[(tail-2+prefix)*4096]^=1;
        check(tail*8,32);
        assert(lastFirst==s.first+tail+2 && lastPages==2);
        check(510*8,8);
        check(511*8,8);
        check(512*8,8);
        check(w.capacityBlks_-16,8);
        check(w.capacityBlks_-8,8);
#ifdef HES_UFS_WIDE
        assert(!outstanding);
        disablePool=true;
        limit=14;
        check(1024*8,28*8);
        assert(!outstanding && lastPages==14);
        limit=28;disablePool=false;
#endif
        // Reverse order forces adjacent runs into different cache slots.
        w=Window{s,UInt64(s.end-s.first)*8};
        w.ahead_=cache.data();
        check(104*8,16);
        check(102*8,16);
        check(100*8,16);
        unsigned joined=reads;
        check(100*8+1,46);
        printf("join width=%u extra reads=%u\n",width,reads-joined);
#ifdef CHECK_JOIN
        assert(reads==joined);
        // Corruption in the middle run must be rejected before any bytes escape.
        unsigned mid=0;
        while(mid<w.streamCount_ && w.streams_[mid].start!=102)++mid;
        assert(mid<w.streamCount_);
        cache[mid*Window::capacity_*4096]^=1;
        check(100*8,48,kIOReturnIOError);
        cache[mid*Window::capacity_*4096]^=1;
        check(100*8,64);
        assert(lastFirst==s.first+106 && lastPages==2);
#endif
        // Two cached runs on the right, one on the left, a two-page hole.
        w=Window{s,UInt64(s.end-s.first)*8};
        w.ahead_=cache.data();
        check(126*8,16);
        check(124*8,16);
        check(120*8,16);
        unsigned oldPhysical=physical, oldReads=reads;
        check(120*8+1,62);
        assert(reads==oldReads+1 && physical==oldPhysical+2);
        assert(lastFirst==s.first+122 && lastPages==2);
        // Corrupt a cached suffix, never deliver the freshly read prefix.
        w=Window{s,UInt64(s.end-s.first)*8};
        w.ahead_=cache.data();
        check(124*8,16);
        cache[4095]^=1;
        check(122*8,32,kIOReturnIOError);
        cache[4095]^=1;
        check(122*8,32);
        assert(lastFirst==s.first+122 && lastPages==2);
        // A sequence of interleaved 16 KiB reads followed by sector rereads.
        w=Window{s,UInt64(s.end-s.first)*8};
        w.ahead_=cache.data();
        unsigned beginReuse=reads;
        for(unsigned pass=0;pass<32;pass++){
            for(unsigned k=0;k<8;k++)check((k*512+pass*12)*8,32);
            for(unsigned k=0;k<8;k++)check((k*512+pass*12)*8+1,6);
        }
        printf("reuse width=%u commands=%u\n",width,reads-beginReuse);
#ifdef CHECK_REUSE
        assert(reads-beginReuse==264);
        unsigned hot=(7*512+31*12);
        unsigned hit=0;
        unsigned capacity=sizeof(w.streams_)/sizeof(w.streams_[0]);
        while(hit<capacity && w.streams_[hit].start!=hot)++hit;
        assert(hit<capacity);
        cache[hit*Window::capacity_*4096+4095]^=1;
        check(hot*8,1,kIOReturnIOError);
        cache[hit*Window::capacity_*4096+4095]^=1;
        check(hot*8,1);
        // Failed digest verification must never populate a new slot.
        corrupt=s.first+400;
        check(400*8,8,kIOReturnIOError);
        corrupt=0;
        unsigned afterBad=reads;
        check(400*8,8);
        assert(reads==afterBad+1);
#endif
        w=Window{s,UInt64(s.end-s.first)*8};
        w.ahead_=cache.data();
        // Interleaved metadata and data requests with delayed sector rereads.
        for(unsigned active:{16u,32u}){
            w=Window{s,UInt64(s.end-s.first)*8};
            w.ahead_=cache.data();
            unsigned startIo=reads;
            for(unsigned pass=0;pass<16;pass++){
                for(unsigned k=0;k<active;k++)check((k*128+pass*6)*8,32);
                for(unsigned k=0;k<active;k++)check((k*128+pass*6)*8+1,6);
            }
            unsigned slots=sizeof(w.streams_)/sizeof(w.streams_[0]);
            printf("delayed active=%u slots=%u reads=%u\n",active,slots,reads-startIo);
            assert(reads-startIo==active/4+16*active*(slots>=active?1:2));
        }
        // Alternating streams in distinct hash groups. Count simulated device commands.
        for(unsigned streams:{1u,2u,4u}) {
            w=Window{s,UInt64(s.end-s.first)*8};
            w.ahead_=cache.data();
            for(unsigned k=0;k<streams;k++)check((1024+k*512)*8,8);
            unsigned baseReads=reads;
            for(unsigned j=1;j<=96;j++)
                for(unsigned k=0;k<streams;k++)check((1024+k*512+j)*8,8);
            printf("width=%u streams=%u requests=%u commands=%u\n",width,streams,96*streams,reads-baseReads);
            if(getenv("CHECK_AHEAD"))assert(reads-baseReads==streams*((96+width-1)/width));
        }
        for(unsigned pattern:{0u,1u,2u}){
            Window fresh{s,UInt64(s.end-s.first)*8};
            w=fresh;
            w.ahead_=cache.data();
            unsigned begin=physical,cmd=reads;
            unsigned seed=123;
            for(unsigned j=0;j<512;j++){
                seed=1664525u*seed+1013904223u;
                unsigned index=pattern==0 ? ((seed>>8)%4096) :
                    pattern==1 ? ((j/2)*16+j%2) : (j%5)*512+j/5;
                check(index*8,8);
            }
            if(getenv("CHECK_ADAPTIVE")){
                if(pattern==1)assert(physical-begin<=544+8*(width-1));
                if(pattern==0)assert(physical-begin<=544);
                if(pattern==2)assert(physical-begin<=532+5*(width-1) && reads-cmd<=5+5*(2+(101+width-1)/width));
            }
            printf("width=%u pattern=%u commands=%u pages=%u\n",width,pattern,reads-cmd,physical-begin);
        }
        // Short independent metadata runs. A single hit in the third
        // request must not restore full speculation for all other streams.
        for(unsigned span:{1u,4u}){
            w=Window{s,UInt64(s.end-s.first)*8};
            w.ahead_=cache.data();
            unsigned begin=physical,cmd=reads,prefetch=hesAheadPages;
            for(unsigned j=0;j<96;++j){
                for(unsigned k=0;k<3;++k)check((j*32+k*span)*8,span*8);
            }
            if(width==28){
                assert(hesAheadPages-prefetch<=1400);
                assert(reads-cmd<=96*3+6);
            }
            printf("triples width=%u span=%u commands=%u pages=%u extra=%u\n",
                   width,span,reads-cmd,physical-begin,hesAheadPages-prefetch);
        }
#ifdef HES_UFS_WIDE
        w=Window{s,UInt64(s.end-s.first)*8};
        w.ahead_=cache.data();
        unsigned extraBefore=hesAheadPages,ioBefore=reads;
        for(unsigned j=0;j<48;++j)check((j*64)*8,32*8);
        assert(hesAheadPages==extraBefore && reads-ioBefore==102);
        printf("isolated 128KiB commands=%u extra=%u\n",reads-ioBefore,hesAheadPages-extraBefore);
#endif
        // After seeing useless pairs, a sustained run must resume prefetch.
        if(getenv("CHECK_ADAPTIVE")){
            Window clean{s,UInt64(s.end-s.first)*8};
            w=clean;
            w.ahead_=cache.data();
            for(unsigned j=0;j<64;j++){
                check(j*16*8,8);
                check((j*16+1)*8,8);
            }
            unsigned begin=reads;
            for(unsigned j=0;j<96;j++)check((2048+j)*8,8);
            assert(reads-begin<=3+(94+width-1)/width);
        }
        w=Window{s,UInt64(s.end-s.first)*8};
        unsigned start=reads, startPages=physical;
        for(unsigned j=0;j<256;j++)check(((j%4)*4096+j/4)*8,8);
        printf("stride width=%u commands=%u pages=%u\n",width,reads-start,physical-startPages);
        if(getenv("CHECK_TABLES"))assert(reads-start==260 && physical-startPages==272);
        check(0,2048);
#ifdef HES_UFS_WIDE
        unsigned oldDual=dual;
        check(0,4096);
        assert(dual-oldDual==17 && !busy[0] && !busy[1]);
        for(unsigned offset:{1u,7u,4089u})check(offset,4096);
        assert(!busy[0] && !busy[1]);
        shortWriteAt=28*4096;
        check(0,4096,kIOReturnIOError,shortWriteAt);
        shortWriteAt=~0u;
        assert(!busy[0] && !busy[1]);
        disablePool=true;
        check(0,4096);
        disablePool=false;
        assert(!busy[0] && !busy[1]);
        corrupt=s.first+1;
        check(0,4096,kIOReturnIOError);
        corrupt=0;
        assert(!busy[0] && !busy[1]);
        fail=s.first+28;
        check(0,4096,kIOReturnIOError,28*4096);
        fail=0;
        assert(!busy[0] && !busy[1]);
        w=Window{s,UInt64(s.end-s.first)*8};
        fail=s.table;
        check(0,8,kIOReturnIOError);
        assert(!tablePending && !outstanding && !w.tag_[0]);
        fail=0;
#endif
#ifdef HES_TABLE_EVICTION
        if(w.capacityBlks_>=512*4096){
            w=Window{s,UInt64(s.end-s.first)*8};
            unsigned begin=reads;
            for(unsigned i=0;i<1536;i++)check((i%512)*4096,8);
            printf("512 groups slots=%u reads=%u\n",w.slots_,reads-begin);
            assert(reads-begin==(w.slots_<512?3072u:2048u));
        }
        for(unsigned slots:{8u,64u,256u,1024u}){
            if(slots>sizeof(w.tag_)/sizeof(w.tag_[0]))continue;
            if(w.capacityBlks_>=128*4096){
                w=Window{s,UInt64(s.end-s.first)*8};
                w.slots_=slots;
                unsigned begin=reads;
                for(unsigned i=0;i<384;++i)check((i%128)*4096,8);
                printf("128 groups slots=%u reads=%u\n",slots,reads-begin);
                assert(reads-begin==(slots<128?768u:512u));
            }
            if(w.capacityBlks_<(slots+1)*4096)continue;
            w=Window{s,UInt64(s.end-s.first)*8};
            w.slots_=slots;
            w.tablesBuffer.resize(slots*16384);
            for(unsigned i=0;i<=slots;i++)check(i*4096,8);
            corrupt=s.table;
            check(0,8,kIOReturnIOError);
            corrupt=0;
            check(0,8);
        }
#endif
        Buffer b{std::vector<unsigned char>(512)};
        // A second request publishes the missing digest table before the
        // original request resumes. One tag must survive and both reads finish.
        w=Window{s,UInt64(s.end-s.first)*8};
#ifdef CHECK_SCRATCH
        w.scratch_=scratch.data();
#endif
        bool nested=false;
        duringRead=[&](unsigned first){
            if(nested || first!=s.table)return;
            nested=true;
            Buffer inner{std::vector<unsigned char>(512)};
            assert(!w.run(&inner,8,1,&completion) && !status && done==512);
        };
        unsigned prior=calls;
        b.direction=kIODirectionIn;
        assert(!w.run(&b,0,1,&completion) && !status && done==512);
        assert(nested && calls==prior+2 && !w.cacheLock_ && !w.scratchBusy_);
        assert(w.tag_[0]==1 && w.tag_[1]==0);
        duringRead=nullptr;
#ifdef HES_UFS_WIDE
        enableAhead=true;
        auto fresh=[&](){
            drainAhead();
            assert(w.refs==1 && !busy[0] && !busy[1]);
            w=Window{s,UInt64(s.end-s.first)*8};w.ahead_=cache.data();
        };
        fresh();
        for(unsigned j=0;j<16;j++)check(8*j,8);
        assert(queued && w.refs==2);
        check(2048*8,8);
        unsigned abortReads=reads;
        drainAhead();assert(reads==abortReads && w.refs==1);
        fresh();
        for(unsigned j=0;j<4;j++)check(64*8*j,64*8);
        assert(queued && w.target_==768);
        unsigned basePages=physical;
        drainAhead();
        // Internal splits do not prefetch. The worker fills all 512 pages.
        assert(physical-basePages==512 && w.covered_==768 && w.refs==1);
        assert(w.backgroundDebt_==512);
        w.trackEnd(w.generation_,256*8,true);
        assert(w.target_==256+28 && !queued);
        unsigned pre=reads,oldHits=hesAheadStats[3];
        check(256*8,256*8);
        assert(reads==pre);
        check(512*8,256*8);
        assert(hesAheadStats[3]-oldHits==512);
        assert(w.backgroundDebt_==0 && w.target_==768+512);
        ceiling=128;w.trackEnd(w.generation_,768*8,true);
        assert(w.target_==768+128);ceiling=512;
        assert(reads==pre+1); // Only the next group's digest.
        printf("2 MiB prefetched, data reads on hit=0, cross-group digest reads=1\n");
        fresh();
        for(unsigned j=0;j<3;j++)check(8*8*j,8*8);
        spare=false;pre=reads;drainAhead();assert(pre==reads);spare=true;
        fresh();
        for(unsigned j=0;j<3;j++)check(8*8*j,8*8);
        corrupt=s.first+36;drainAhead();corrupt=0;
        check(36*8,8,kIOReturnIOError);
        fresh();
        for(unsigned j=0;j<3;j++)check(8*8*j,8*8);
        bool jumped=false;
        duringRead=[&](unsigned){
            if(jumped)return;
            jumped=true;w.trackBegin(300*8,8);
        };
        drainAhead();duringRead=nullptr;
        assert(jumped && !w.covered_ && !busy[0]);
        for(unsigned caught:{1u,8u,27u,28u,32u}){
            fresh();
            for(unsigned j=0;j<3;j++)check(16*8*j,16*8);
            unsigned saved=hesAheadStats[2],lost=hesAheadStats[5],issued=hesAheadStats[1];
            bool raced=false;
            duringRead=[&](unsigned){
                if(raced)return;
                raced=true;w.trackBegin(48*8,caught*8);
            };
            drainAhead();duringRead=nullptr;
            assert(raced && !busy[0] && w.refs==1);
            assert(hesAheadStats[5]-lost==(caught<28?caught:28));
            assert(hesAheadStats[2]-saved+hesAheadStats[5]-lost==hesAheadStats[1]-issued);
            if(caught<28){
                pre=reads;oldHits=hesAheadStats[3];
                check((48+caught)*8,(28-caught)*8);
                assert(reads==pre && hesAheadStats[3]-oldHits==28-caught);
            }else assert(!w.covered_);
        }
        printf("In-flight prefetch suffix, full overtake and discard accounting OK\n");
        fresh();
        for(unsigned j=0;j<3;j++)check(8*8*j,8*8);
        w.stopping_=true;pre=reads;drainAhead();assert(pre==reads && w.refs==1);
        fresh();
        for(unsigned j=0;j<3;j++)check(w.capacityBlks_-8*(52-16*j),16*8);
        pre=physical;drainAhead();assert(physical-pre==4);
        fresh();enableAhead=false;hesAheadCall=nullptr;
#endif
        unsigned before=reads;
        assert(w.run(&b,w.capacityBlks_,1,&completion)==kIOReturnBadArgument);
        assert(w.run(&b,0,~UInt64(0),&completion)==kIOReturnBadArgument);
        b.direction=0;
        assert(w.run(&b,0,1,&completion)==kIOReturnNotWritable && before==reads);
    }
#ifdef HES_UFS_WIDE
    assert(!outstanding && !tablePending && overlaps>0);
    printf("table and data overlap opportunities=%u\n",overlaps);
#endif
    printf("%u completions, %u reads, 3 volumes OK\n",calls,reads);
    printf("staging allocations=%u\n",allocations);
    fclose(image);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    directory = Path(tmp)
    generate(directory / 'pins.h')
    exe = directory / 'window'
    subprocess.run(['xcrun','clang++',*(['-DHES_UFS_WIDE'] if os.getenv('CHECK_WIDE') else []),*(['-DCHECK_SCRATCH'] if 'scratchBusy_' in source and not os.getenv('NO_SCRATCH') else []),*(['-DCHECK_JOIN'] if 'joinedPages' in source else []),*(['-DCHECK_REUSE'] if 'demanded=' in source else []),'-std=c++17','-fsanitize=address,undefined',
                    *(['-DHES_TABLE_EVICTION'] if os.getenv('CHECK_EVICTION') else []),'-I',tmp,'-x','c++','-','-o',exe],input=harness.replace('AHEAD_CODE',(here/'window_ahead.inc').read_text().replace('HesWindow','Window')).replace('CACHE_FIELDS',source[source.index('unsigned tag_'):source.index('unsigned char *ahead_')]).replace('READ_LOOP',loop).replace('AHEAD_FIELDS',source[source.index('unsigned char *ahead_'):source.index('bool online_')]),
                   text=True,check=True)
    subprocess.run([exe,here.parents[1]/'private/d105-work/hes-system.shngroot'],check=True)
