#include <cstdint>
#include <cassert>
#include <cstring>
using boolean_t=bool;
static uint32_t words[16384],slot=1,tag=7,physical=0xb8000000;
static int refs;
extern "C" bool PE_parse_boot_argn(const char *name,void *out,int size){
    assert(size==4);
    *static_cast<uint32_t *>(out)=strcmp(name,"heshold117")?tag:slot;
    return true;
}
enum {kIOMapAnywhere=1,kIOMapReadOnly=2,kIOMapCopybackCache=4};
struct IOMemoryMap {
    uintptr_t getVirtualAddress(){return uintptr_t(words);}
    unsigned getLength(){return sizeof(words);}
    unsigned getPhysicalAddress(){return physical;}
    void release(){--refs;}
};
struct IODeviceMemory {
    static IODeviceMemory *withRange(unsigned base,unsigned len){
        assert(base==0xb8000000 && len==65536);
        static IODeviceMemory mem; ++refs;return &mem;
    }
    IOMemoryMap *map(unsigned flags){assert(flags==7);static IOMemoryMap m;++refs;return &m;}
    void release(){--refs;}
};
#include "recheck122.inc"
int main(){
    for(unsigned i=0;i<16384;i++)words[i]=((i&1)?tag:physical)^(0x9e3779b9u*i);
    uint32_t bad;
    assert(hesRecheck122(bad)==8 && !bad && !refs);
    words[16383]++;
    assert(hesRecheck122(bad)==5 && bad==1 && !refs);
    physical+=65536;
    assert(hesRecheck122(bad)==3 && bad==0xffffffff && !refs);
    tag=0;assert(hesRecheck122(bad)==2 && !refs);
    slot=2049;assert(hesRecheck122(bad)==1 && !refs);
}
