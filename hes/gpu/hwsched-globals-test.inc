// Host-only test for the TTBR handoff. Each VM owns separate handles.
#include "hwsched_globals.h"
namespace GlobalTest {
struct Mem {size_t length=4096; size_t bytes(){return length;}};
struct Block {
    Mem memory{};
    uint64_t gpuVA=globalBase,gpuHandle=1;
    unsigned flags=0x33f,kind=1,bytes=4096;
    bool used=true;
};
struct Vm {
    unsigned count=0,fail=0;
    struct Entry {Mem *mem; uint64_t addr; unsigned prot;};
    Entry e[globalSlots]{};
    int describe(uint64_t h,uint64_t *va,size_t *n,unsigned *prot) {
        if (!h || h>count) return 1;
        auto &x=e[h-1]; *va=x.addr; *n=x.mem->bytes(); *prot=x.prot;
        return 0;
    }
    int map(Mem *mem,unsigned upper,uint64_t addr,unsigned prot,unsigned wb,unsigned share,uint64_t *h) {
        assert(!upper && !wb && share==2 && (prot==9 || prot==11));
        if (count+1==fail) return 1;
        e[count]={mem,addr,prot}; *h=++count;
        return 0;
    }
};
void test() {
    Vm kernel{},vm{};
    Block a{},b{},other{};
    b.gpuVA+=31*globalStride; b.flags=3;
    other.gpuVA+=globalStride;other.flags=5;
    Block *slots[globalSlots]{};
    slots[0]=&a; slots[31]=&b; slots[1]=&other;
    assert(!kernel.map(&a.memory,0,a.gpuVA,11,0,2,&a.gpuHandle));
    assert(!kernel.map(&b.memory,0,b.gpuVA,9,0,2,&b.gpuHandle));
    uint64_t h[globalSlots]{};
    unsigned n=0,skip=0;
    auto run=[&](){return mapGlobals(slots,kernel,vm,h,n,skip);};
    assert(run() && n==2 && skip==1 && vm.count==2);
    assert(h[0]==1 && h[31]==2 && !h[1] && vm.e[1].mem==&b.memory && vm.e[1].prot==9);
    assert(!run() && vm.count==2);
    h[0]=h[31]=0;vm={};
    assert(!mapGlobals(slots,kernel,kernel,h,n,skip));
    for (unsigned flags:{0x1007u,0u,0x83u,3u}) {
        a.flags=flags; assert(!run() && !vm.count);
    }
    a.flags=7; a.kind=5; assert(!run() && !vm.count);
    a.kind=1; a.memory.length=globalStride+1; assert(!run() && !vm.count);
    a.memory.length=4096; a.gpuVA+=4096; assert(!run() && !vm.count);
    a.gpuVA=globalBase; vm.fail=2;
    assert(!run() && vm.count==1 && h[0]==1 && !h[31]); // rollback can still see handle 1
    std::puts("GMU globals: kernel identity, bounds, permissions, secure exclusion, partial mapping passed");
}
}
static void checkContextBad() {
    for (unsigned n=1;n<=16;++n) {
        Firmware f(Normal);
        uint32_t msg[16]={(0x1adu<<16)|(n<<8)|150u,0,1,0,7,0,0,0,608,
                          0x20002,7,8,0x20001,3,0xae,0};
        f.emit(msg,n);
        Report r{};
        assert(checkEvents(f.h,r)==Fault && f.shared[28]==1020 && !r.retired);
        assert(r.badCode==(n<9?0u:608u));
        assert(r.badKey==(n<15?0u:3u) && r.badValue==(n<15?0u:0xaeu));
    }
    RenderModel m;
    assert(m.adopt()==Ack);
    uint32_t msg[16]={0x1ad01096,0,1,0,1,0,0,0,601,0xffff0001};
    m.emit(msg,16); m.pages[5]=8;
    assert(m.r.drain(m.h,m)==Fault && m.r.events.badCode==601 && !m.r.events.badKey);
    assert(m.r.events.consumed==8 && m.r.events.eop==1);
    std::puts("GMU CONTEXT_BAD: wrap, truncation, malformed sections and queue snapshot passed");
}
