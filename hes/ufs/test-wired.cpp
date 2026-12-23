#include "exit_record.h"
#include "pool_probe.h"
#include "pair137.h"
#include "lease139.h"
#include "rehearse.h"
#include <cassert>
#include <initializer_list>
#include <cstdlib>
using namespace hesufs;
struct Kernel {
    static inline unsigned calls, fail, live;
    static inline uintptr_t ptr[10]{};
    static inline size_t sizes[10]{};
    static uint8_t *alloc(size_t n) {
        unsigned k = calls++;
        assert(k < 10);
        if (k == fail || k + 20 == fail)
            return nullptr;
        ++live;
        sizes[k] = n;
        auto p = static_cast<uint8_t *>(std::aligned_alloc(4096, n));
        ptr[k] = uintptr_t(p);
        return p;
    }
    static void release(uint8_t *p, size_t n) {
        for (unsigned i = 0; i < 10; i++)
            if (ptr[i] == uintptr_t(p)) {
                assert(n == sizes[i]);
                ptr[i] = 0;
                --live;
                std::free(p);
                return;
            }
        assert(false);
    }
    static uint64_t translate(uint8_t *p) {
        for (unsigned i = 0; i < 10; i++) {
            uintptr_t off = uintptr_t(p) - ptr[i];
            if (ptr[i] && off < sizes[i]) {
                if (fail == 32 && off == 8192) return 0x900000;
                if (fail == 5 && i == 2)
                    return 1ULL << 36;
                if (fail == 6 && off == 4095)
                    return 0;
                if (fail == 7 && i == 3)
                    return 0x100000 + (off & 4095);
                if (fail == 30 && i == 9)
                    return 0x100000 + (off & 4095);
                return (i + 1) * 0x100000 + (off >> 12) * 8192 + (off & 4095);
            }
        }
        return 0;
    }
};
struct HighKernel:Kernel {
    static inline unsigned visits;
    static uint64_t translate(uint8_t *p){
        auto a=Kernel::translate(p);
        if(a==0x100000 && ++visits==3 && fail==10)a+=4096;
        // Management slot ends 543 bytes into its second page.
        if(fail==11 && a==0x30221f)return 0;
        return a+0x900000000ULL;
    }
};
int main() {
    PoolProbe probe{};
    auto managed=[](unsigned pn){return pn>=0x900000;};
    probe.run<HighKernel>(0,managed);
    assert(probe.status==2 && !Kernel::calls);
    for(unsigned i:{0u,1u,2u,3u,5u,6u,7u,8u,9u,10u}){
        Kernel::calls=HighKernel::visits=0;Kernel::fail=i;
        probe.run<HighKernel>(0xd5c7031f,[&](unsigned pn){return i!=9 && managed(pn);});
        assert(!Kernel::live);
        if(i<4)assert(probe.status==0x10+i);
        if(i==5 || i==6)assert(probe.status>=0x10 && probe.status<0x14);
        if(i==7)assert(probe.status==0x43);
        if(i==8)assert(probe.status==1 && probe.pages==28 && probe.high==28 &&
            probe.gaps==24 && probe.lowPn==0x900100 && probe.highPn==0x900400);
        if(i==9)assert(probe.status==0x30);
        if(i==10)assert(probe.status==0x50);
    }
    for(unsigned shift:{12u,14u}){
        Kernel::calls=HighKernel::visits=0;Kernel::fail=8;
        unsigned visits=0;
        probe.run<HighKernel>(0xd5c7031f,[&](unsigned pn){
            ++visits;
            return cpuPageFor4K(pn,shift)==((uint64_t(pn)*4096)>>shift);
        });
        assert(!Kernel::live && probe.status==1 && visits==28 && probe.pages==28);
    }
    for (unsigned i = 0; i <= 8; i++) {
        Kernel::calls = 0;
        Kernel::fail = i;
        Check133 r{};
        Rehearsal<Kernel> test(r);
        test.run();
        assert(r.clean && !Kernel::live && (r.stage == 8) == (i == 8));
    }
    for(unsigned i:{8u,11u}){
        Kernel::calls=HighKernel::visits=0;Kernel::fail=i;
        Check133 r{};
        Rehearsal<HighKernel> test(r);
        test.run();
        assert(r.clean && !Kernel::live && r.verified==28 && r.cleared==28);
        assert(r.slotsChecked==(i==8?32u:31u));
        assert(r.stage==(i==8?8u:3u));
        assert(r.nopMask==(i==8?7u:0u));
    }
    for(unsigned fault:{25u,26u,27u,8u}){
        Kernel::calls=HighKernel::visits=0;Kernel::fail=fault;
        Check133 r{};
        Rehearsal<HighKernel> test(r);
        test.run(true);
        assert(!Kernel::live && r.clean && r.cleared==28);
        assert(r.nopMask==(fault==8?15u:7u) && r.stage==(fault==8?8u:3u));
    }
    assert(common137(0x90000000) && common137(0xf0000000ULL - Aperture::length()));
    assert(!common137(0x8ffff000) && !common137(1ULL << 32) && !common137(0xeffff000));
    for (unsigned i = 20; i <= 31; i++) {
        Kernel::calls = 0;
        Kernel::fail = i;
        Pair137<Kernel> test;
        auto r = test.run();
        assert(r.clean && !Kernel::live);
        if (i < 30)
            assert(r.stage == 1);
        if (i == 30)
            assert(r.stage == 2);
        if (i == 31)
            assert(r.stage == 8 && r.paired == 28 && r.survived == 28);
    }
    Slot139 slot;
    Bank138 bank{8,0,0x40,0x20003,0x100ff,0xe0,0x400,0};
    for(unsigned fault=0;fault<4;fault++){
        Kernel::calls=0;Kernel::fail=fault==1?0:8;
        Lease139<Kernel> a(slot),b(slot);
        assert(a.step(1,0x13909,bank,0)==1);
        assert(a.step(1,0x13908,bank,0)==(fault==1?3:7));
        if(fault==1)continue;
        assert(b.step(1,0x13908,bank,0)==2);
        if(fault==2)continue;
        assert(a.step(2,0x13908,bank,fault==3)==(fault==3?1:8));
    }
    assert(!Kernel::live && slot.take(1) && slot.drop(1));
    for(unsigned fault=0;fault<10;++fault){
        Kernel::calls=0;
        Kernel::fail=fault==9?0:8;
        unsigned samples=0;
        unsigned result=rehearse139<Kernel>(slot,fault==1?0:0x13908,bank,[&](){
            ++samples;
            assert(Kernel::live==1 && !slot.take(1));
            auto next=bank;
            if(fault==2)next.stage=5;
            if(fault==3)next.route=0;
            if(fault==4)next.mode=0;
            if(fault==5)next.smr=0;
            if(fault==6)next.fsr=0;
            if(fault==7)next.attr=0;
            if(fault==8)Kernel::fail=32;
            return next;
        });
        unsigned expected[]={8,1,9,9,1,9,1,1,4,3};
        assert(result==expected[fault] && samples==((fault==1 || fault==9)?0u:1u));
        assert(!Kernel::live && slot.take(1) && slot.drop(1));
    }
    // After a failed drain the allocator must retain the original block.
    Kernel::calls = 0;
    Kernel::fail = 8;
    Wired<Kernel> w;
    assert(!w.pin(0) && !w.pin(4095) && !w.pin(rounded(Data) + 4096));
    auto p = w.pin(4096);
    assert(p && Kernel::live == 1);
    uint64_t pa = 0;
    assert(w.physical(p, pa) && !w.physical(p + 1, pa));
    w.quarantine({p, 1ULL << 32}, 4096);
    w.unpin(p, 4096);
    assert(Kernel::live == 1 && !w.empty() && !w.physical(p, pa) && !w.pin(4096));
    Kernel::release(p, 4096); // mock domain teardown
}
