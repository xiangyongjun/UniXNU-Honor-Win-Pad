#include "provider.h"
#include "wired.h"
#include <cassert>
using namespace hesufs;
struct UsbTestPool {
    alignas(4096) static inline uint8_t bytes[24576];
    static inline unsigned used;
    static uint8_t *alloc(size_t n){used+=n;assert(used<=sizeof bytes);return bytes+used-n;}
    static void release(uint8_t *,size_t){}
    static uint64_t translate(uint8_t *p){return 0x980000000ULL+(p-bytes);}
};
int main(){
    Wired<UsbTestPool> mem;
    Tables t;
    auto root=mem.buildRoot(t,0xa0000000);
    auto data=mem.pin(4096),trb=mem.pin(4096);
    constexpr uint64_t base=0x980000000ULL;
    assert(root && data && trb);
    assert(t.mapCoherentRW(0xa0000000,base+16384));
    assert(t.mapCoherentRW(0xa0001000,base+20480));
    for(unsigned fault=0;fault<7;++fault){
        UsbPages pages;
        assert(!pages.bind(mem,3,base+4096,root,data,trb));
        assert(pages.bind(mem,3,base,root,data,trb));
        Registry r{};
        r.usb.active=3;r.usbRoot=base;r.exclusive=true;r.usbPages=&pages;
        r.pageAvailable=[](uintptr_t,uint64_t pa){return pa!=base+28672;};
        Provider provider(r);
        for(unsigned n=0;n<6;n++)assert(!provider.separatePage(base+n*4096));
        assert(!provider.separatePage(base+28672));
        assert(provider.separatePage(base+24576));
        auto words=reinterpret_cast<uint64_t *>(root);
        if(fault<4)words[512*fault+511]=3;
        if(fault==4)r.usbRoot+=4096;
        if(fault==5)r.usb.active++;
        if(fault==6)r.usbPages=nullptr;
        assert(!provider.separatePage(base+24576));
        if(fault<6)assert(!pages.matches(3,base));
        if(fault<4){
            words[512*fault+511]=0;
            assert(!provider.separatePage(base+24576));
        }
    }
}
