#include "exit_record.h"
#include <cassert>
using UINT64=uint64_t;
using UINT8=uint8_t;
struct EFI_MEMORY_DESCRIPTOR {uint32_t Type,pad; uint64_t PhysicalStart,VirtualStart,NumberOfPages,Attribute;};
static EFI_MEMORY_DESCRIPTOR Map[2]={{4,0,0xc2386000,0,1,0},{7,0,0xc2387000,0,1,0}};
static uintptr_t MapSize=sizeof(Map),Stride=sizeof(Map[0]);
using UINT32=uint32_t;
using UINTN=uintptr_t;
#define CONST const
constexpr unsigned HES116_SIZE=65536;
static uint32_t backing[32768];
static uint32_t *page=reinterpret_cast<uint32_t *>((uintptr_t(backing)+65535)&~uintptr_t(65535));
static uint32_t regs[64],reads,flushes;
static uint32_t MmioRead32(uintptr_t addr){
    assert(addr>=0x1d84000 && addr<=0x1d84080 && !(addr&3));
    ++reads;
    return regs[(addr-0x1d84000)/4];
}
static void DarwinFlush(uintptr_t addr,unsigned n){
    assert(addr==uintptr_t(page)+65536-64 && n==64);
    ++flushes;
}
constexpr UINT64 EFI_MEMORY_RUNTIME=1ull<<63;
static int change=-1;
static bool drift=false;
static unsigned RuntimeProbe=0, ImageProbe=0, PathProbe=0, HostProbe=0, BootFlags=0, Count=3, Other=2, Ufs=1, Unknown=0, Scan=0;
#define EFI_ERROR(x) (x)
static void attempt(unsigned Check116,uintptr_t Held116,bool success){
    UINT32 BlockProbe=0x0fffffff;
#include "../scripts/block_count.inc"
#include "../scripts/raw_queues.inc"
    if(drift)regs[21]^=1;
#include "../scripts/exit_record.inc"
    if(success){
        if(change>=0)regs[change]^=1;
#include "../scripts/exit_commit.inc"
        if(change>=0)regs[change]^=1;
    }
}
int main(){
    using namespace hesufs;
    uintptr_t base=uintptr_t(page);
    constexpr unsigned tag=123;
    page[1]=tag^0x9e3779b9;
    regs[20]=0xc2385000;regs[28]=0xc2386000;regs[24]=1;
    regs[12]=0x10f;regs[8]=0x400;regs[13]=1;
    auto cls=[](unsigned pn,bool address,bool valid,bool loader=false){
        return ExitRecord::pageClass(pn,0x100000000ULL,0x100002000ULL,
            0xc238a000,0xc238c000,address,valid,loader);
    };
    assert(cls(0xc2389,false,false)==0x80);
    assert(cls(0xc238a,false,false)==0x90);
    assert(cls(0xc238b,true,true)==0x95);
    assert(cls(0xc238c,false,false,true)==0x82);
    assert(cls(0x100000,true,false)==0x8c);
    assert(cls(0x100001,true,true)==0x8d);
    assert(cls(0x100002,false,false)==0x80);
    ExitRecord rec{};
    Snapshot s{};
    s.tr=1;s.hcs=0x10f;s.is=0x400;s.hce=1;
    attempt(7,base,true);attempt(8,0,true);
    assert(!reads && !flushes);
    attempt(8,base,false);
    assert(reads==16 && !flushes && !rec.capture(page,base,tag));
    attempt(8,base,true);
    assert(reads==44 && flushes==1 && rec.capture(page,base,tag));
    assert(!rec.exitDelta() && !rec.difference(s,regs[20],regs[28]));
    assert(!rec.capture(page,base,tag+1) && !rec.capture(page,base+1,tag));
    for(unsigned i=16384-16;i<16384;i++){
        page[i]^=1;
        assert(!rec.capture(page,base,tag) && rec.difference(s,0,0)==0xffff);
        page[i]^=1;
    }
    unsigned offsets[]={20,21,28,29,22,30,24,32,12,8,9,13};
    for(unsigned i=0;i<12;i++){
        change=offsets[i];
        attempt(8,base,true);
        assert(rec.capture(page,base,tag) && rec.exitDelta()==(1u<<i));
        assert(!rec.difference(s,regs[20],regs[28]));
        change=-1;
        regs[offsets[i]]^=1;
        attempt(8,base,true);
        regs[offsets[i]]^=1;
        assert(rec.capture(page,base,tag));
        assert(rec.difference(s,regs[20],regs[28])==(1u<<i));
    }
    // Both queue bases moved one page on the next boot.
    regs[20]=0xc2386000;
    regs[28]=0xc2387000;
    attempt(8,base,true);
    assert(rec.capture(page,base,tag));
    assert(!rec.difference(s,regs[20],regs[28]));
    assert(rec.difference(s,0xc2385000,0xc2386000)==5);
    assert(rec.data[0]==0x60000704);
    auto check=[&](unsigned code){
        attempt(8,base,true);
        assert(rec.capture(page,base,tag) && rec.data[0]==(0x60000000u|code));
    };
    Map[0].NumberOfPages=2;check(0xfd04);
    Map[0].NumberOfPages=0;check(0x07fe);
    Map[1].Type=0x80000001;check(0x78fe);
    regs[20]=0;check(0x78ff);
    Stride=0;check(0xffff);
    Stride=sizeof(Map[0]);--MapSize;check(0xffff);
    MapSize=sizeof(Map);regs[20]=0xc2385000;regs[28]=0xc2386000;
    Map[0]={5,0,0xc2385000,0,2,0};
    check(0x0505);
    Map[0].Attribute=EFI_MEMORY_RUNTIME;check(0x8585);
    assert(rec.span(0)==0x8000 && rec.inventory()==0x0300210);
    assert(!rec.difference(s,regs[20],regs[28]));
    drift=true;check(0x85fb);assert(!rec.span(0));
    drift=false;regs[21]=16;check(0x85fa);
    assert(rec.difference(s,regs[20],regs[28])==2);
    regs[21]=0;regs[20]=0xc2387000;regs[28]=0xc2388000;
    Map[1]={5,0,0xc2380000,0,16,EFI_MEMORY_RUNTIME};
    Map[0].NumberOfPages=0;check(0x8585);
    assert(rec.span(0)==0x40007 && !rec.span(1));
    Map[1].NumberOfPages=16384;check(0x8585);
    assert(!rec.span(0) && !rec.span(1));
    Map[1]={5,0,0xc1c44000,0,0xd50,EFI_MEMORY_RUNTIME};
    regs[20]=0xc2384000;regs[28]=0xc2385000;check(0x8585);
    assert(rec.span(0)==((0xd50u<<14)|0x740));
    assert(!rec.difference(s,regs[20],regs[28]));
    unsigned n=0;
    const unsigned expected[]={0xc2384,0xc2385,0xc1c44,0xc2993};
    auto classify=[&](unsigned pn){
        assert(n<4 && pn==expected[n]);
        return 0x80u+n++;
    };
    assert(rec.pageReport(12,classify)==0x80818283 && n==4);
    n=0;assert(rec.pageReport(14,classify)==0x80818283 && n==4);
    assert(!rec.pageReport(13,classify));
    auto bad=rec;bad.valid=false;assert(!bad.pageReport(12,classify));
    bad=rec;bad.data[0]^=128;assert(!bad.pageReport(12,classify));
    bad=rec;bad.data[5]+=4096;assert(!bad.pageReport(12,classify));
    bad=rec;bad.data[4]=((2u<<14)|1)<<4;assert(!bad.pageReport(12,classify));
    bad=rec;bad.data[3]=4096;bad.data[5]=8192;assert(!bad.pageReport(12,classify));
    bad=rec;bad.data[4]|=1;bad.data[6]|=1;
    assert(bad.pageReport(12,[](unsigned pn){assert(pn>0xfffff);return 0x81u;})==0x81818181);
    Scan=1;check(0x8585);assert(rec.inventory()==0xfffffff);
    Scan=0;Unknown=15;check(0x8585);assert(rec.inventory()==0xfffffff);
    Unknown=0;Count=1;Other=Ufs=0;check(0x8585);assert(rec.inventory()==0x100000);
    for(unsigned flags=0;flags<256;flags++){
        BootFlags=flags;check(0x8585);
        assert(rec.inventory()==(0x100000u|(flags<<12)));
        assert(!rec.difference(s,regs[20],regs[28]));
    }
    for(RuntimeProbe=0;RuntimeProbe<16;++RuntimeProbe)for(ImageProbe=0;ImageProbe<16;++ImageProbe)for(PathProbe=0;PathProbe<16;++PathProbe)for(HostProbe=0;HostProbe<16;++HostProbe){
        attempt(8,base,true);
        assert(rec.capture(page,base,tag) && rec.runtimeProbe()==RuntimeProbe && rec.imageProbe()==ImageProbe && rec.pathProbe()==PathProbe && rec.hostProbe()==HostProbe && !rec.exitDelta());
    }
    RuntimeProbe=ImageProbe=PathProbe=HostProbe=0;
    Other=15;check(0x8585);assert(rec.inventory()==0xfffffff);
}
