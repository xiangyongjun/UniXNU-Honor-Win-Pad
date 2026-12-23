#include "../ufs/canoe_its.h"
#include <IOKit/IOBufferMemoryDescriptor.h>
#include <kern/task.h>
extern "C" bool armcpu_its_frames(uintptr_t *,uint64_t *,void (*)(unsigned,unsigned));
struct HesItsBus {
    hesufs::CanoeIts its{};
    uintptr_t map[3]{},cfg3=0;
    uint64_t redist[2]{},pa=0,*data=nullptr;
    IOBufferMemoryDescriptor *memory=nullptr;
    unsigned seen[2]{},enabled=0,events[2]{},report=0;
    static void interrupt(unsigned q,unsigned cpu);
    unsigned distributorType(){
        IODeviceMemory *mem=IODeviceMemory::withRange(0x17000000,4096);
        IOMemoryMap *view=mem?mem->map(kIOMapAnywhere|kIOMapInhibitCache):nullptr;
        if(mem)mem->release();
        if(!view)return ~0u;
        unsigned type=view->getVirtualAddress() && view->getLength()>=8?
            diskIO.load(view->getVirtualAddress()+4):~0u;
        view->release();
        return type;
    }
    bool frames(){return armcpu_its_frames(map+1,redist,interrupt);}
    bool delivered(){
        return __atomic_load_n(seen,__ATOMIC_ACQUIRE)==16 &&
               __atomic_load_n(seen+1,__ATOMIC_ACQUIRE)==32;
    }
    bool allocate(){
        memory=IOBufferMemoryDescriptor::inTaskWithPhysicalMask(kernel_task,
            IOOptionBits(kIOMemoryPhysicallyContiguous)|IOOptionBits(kIODirectionInOut),
            its.bytes,0x000000ffffff0000ull);
        if(!memory)return false;
        if(memory->prepare()!=kIOReturnSuccess){
            memory->release();memory=nullptr;return false;
        }
        IOByteCount len=0;
        pa=memory->getPhysicalSegment(0,&len,kIOMemoryMapperNone);
        data=static_cast<uint64_t *>(memory->getBytesNoCopy());
        if(!data || len<its.bytes || !pa || (pa&65535) || pa>(1ull<<40)-its.bytes){
            memory->complete();memory->release();
            memory=nullptr;data=nullptr;pa=0;return false;
        }
        memset(data,0,its.bytes);
        return true;
    }
    void clean(){
        for(unsigned i=0;i<its.bytes;i+=diskIO.stride){
            auto a=reinterpret_cast<uintptr_t>(data)+i;
            __asm__ volatile("dc civac, %0"::"r"(a):"memory");
        }
        barrier();
    }
    void pause(){IODelay(5);}
    static void barrier(){__asm__ volatile("dsb sy":::"memory");}
    unsigned get32(unsigned r,unsigned off){return diskIO.load(map[r]+off);}
    uint64_t get(unsigned r,unsigned off){
        uint64_t v=*reinterpret_cast<volatile uint64_t *>(map[r]+off);barrier();return v;
    }
    void put(unsigned r,unsigned off,uint64_t v){
        *reinterpret_cast<volatile uint64_t *>(map[r]+off)=v;barrier();
    }
    void put32(unsigned r,unsigned off,unsigned v){
        *reinterpret_cast<volatile unsigned *>(map[r]+off)=v;barrier();
    }
};
static HesItsBus hesIts;
