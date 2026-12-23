extern "C++" {
#include "../ufs/context-io.h"
#include "../ufs/canoe_s1.h"
#include <IOKit/IOBufferMemoryDescriptor.h>
#include <kern/task.h>
struct HesUfsDomain : hesufs::ContextIO {
    hesufs::CanoeS1 s1{};
    // Cumulative wall times per calling thread. Waiters can overlap.
    uint64_t cost[4]{}; // descriptor setup, S1 lock wait, install, revoke
    void charge(unsigned part,uint64_t begin,uint64_t end){
        __atomic_fetch_add(cost+part,end-begin,__ATOMIC_RELAXED);
    }
    IOBufferMemoryDescriptor *pinned=nullptr;
    IOLock *lock=nullptr;
    static unsigned read(uintptr_t a){
        unsigned value=*reinterpret_cast<volatile unsigned *>(a);
        __asm__ volatile("dsb oshld" ::: "memory");
        return value;
    }
    bool contextOwned(unsigned asid){
        return !asid && read(hesGrPage+0x800)==0x80000060 && !read(hesGrPage+0xc00) &&
               !read(hesGrPage+0x48) && readGr1(0)==0x1f000 && readGr1(0x800)==1;
    }
    bool waitUs(unsigned us){IODelay(us);return true;}
    bool quiet(){
        return !read(hesLateHciPage+0x60) && !read(hesLateHciPage+0x58) &&
               !read(hesLateHciPage+0x80) && !read(hesLateHciPage+0x78) &&
               !read(hesLateHciPage+0x300) && !read(hesLateHciPage+0x24) &&
               read(hesLateHciPage+0x20)==0x400 && read(hesLateHciPage+0x34)==1;
    }
    void prepare(unsigned base,uint64_t ext,unsigned bytes){
        if(!hesWideReserved || !hesGrPage || !hesGrAttr || !hesBatchMode ||
           read(hesGrPage+0x28)!=0x5211 || hesOccupancy.failure ||
           !bindPages(0,reinterpret_cast<volatile unsigned *>(hesGrAttr),
                         reinterpret_cast<volatile unsigned *>(hesBatchMode)) ||
           !contextOwned(0)){s1.reason(1);return;}
        lock=IOLockAlloc();
        if(!lock){s1.reason(2);return;}
        constexpr unsigned size=hesufs::CanoeS1::tableCount*4096;
        pinned=IOBufferMemoryDescriptor::inTaskWithPhysicalMask(kernel_task,
            IOOptionBits(kIOMemoryPhysicallyContiguous)|IOOptionBits(kIODirectionInOut),
            size,0x0000000ffffff000ull);
        if(!pinned || pinned->prepare()!=kIOReturnSuccess){
            if(pinned)pinned->release();
            pinned=nullptr;s1.reason(2);return;
        }
        IOByteCount len=0;
        auto pa=pinned->getPhysicalSegment(0,&len,kIOMemoryMapperNone);
        auto va=static_cast<uint64_t *>(pinned->getBytesNoCopy());
        if(va && !(uintptr_t(va)&4095) && len>=size){
            __builtin_memset(va,0,size);
            if(s1.prepare(va,pa,base,ext,bytes))return;
        }
        pinned->complete();pinned->release();pinned=nullptr;s1.reason(3);
    }
    bool attached(){return s1.phase()==s1.Live;}
    bool held(bool full){
        unsigned p=s1.phase();
        if(p==s1.Live){
            if(full)return s1.current(*this);
            unsigned fsr=faultStatus();
            if(!(fsr&~0x600u) && contextRead(0)==s1.ctl)return true;
            __atomic_store_n(s1.stats+6,fsr,__ATOMIC_RELAXED);
            return s1.isolate(14);
        }
        return p!=s1.Switching && p!=s1.Isolated &&
               read(hesBatchMode)==s1.original && read(hesBatchMode+0x58)==0x400;
    }
    hesufs::CanoeIova::Result map(const hesufs::CanoePool::Scatter &sg,hesufs::CanoeS1::Mapping &m,
            const hesufs::CanoePool::Scatter *second,hesufs::CanoeS1::Mapping *next){
        auto queued=hesDeviceClock();
        IOLockLock(lock);
        auto begin=hesDeviceClock();
        auto result=s1.map(*this,sg,m,second,next);
        auto end=hesDeviceClock();
        IOLockUnlock(lock);
        charge(1,queued,begin);charge(2,begin,end);
        return result;
    }
    bool release(const hesufs::CanoeS1::Mapping &m,bool completed,const hesufs::CanoeS1::Mapping *next){
        auto queued=hesDeviceClock();
        IOLockLock(lock);
        auto begin=hesDeviceClock();
        bool ok=s1.release(*this,m,completed,next);
        auto end=hesDeviceClock();
        IOLockUnlock(lock);
        charge(1,queued,begin);charge(3,begin,end);
        return ok;
    }
};
static HesUfsDomain hesUfsDomain{};
}
