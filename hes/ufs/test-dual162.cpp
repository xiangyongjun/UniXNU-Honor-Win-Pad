#include "../usb/audit157.h"
#include "../usb/trb162.h"
#include "tables.h"
#include <cassert>
struct Mem162 {
    alignas(4096) uint64_t table[4][512]{};
    alignas(4096) uint8_t events[4096]{};
    hesusb::Trb162::Page trb{};
    uint8_t *root(){return reinterpret_cast<uint8_t*>(table);}
    uint8_t *transfer(){return reinterpret_cast<uint8_t*>(&trb);}
    bool physical(uint8_t *p,uint64_t &pa){
        for(unsigned i=0;i<6;++i){
            if(p==(i==5?transfer():i==4?events:root()+4096*i)){
                pa=0x800000000ull+0x4000*i;return true;
            }
        }
        return false;
    }
};
int main(){
    Mem162 m;
    hesufs::Tables t;
    hesufs::Tables::Page pool[4]{};
    for(unsigned i=0;i<4;++i)pool[i]={m.table[i],0x800000000ull+0x4000*i};
    constexpr auto bus=hesusb::Trb162::bus;
    assert(t.build(pool,4,40,36,bus-4096));
    assert(t.mapCoherentRW(bus-4096,0x800010000ull));
    assert(!t.mapCoherentRW(bus,0x800010000ull));
    assert(t.mapCoherentRW(bus,0x800014000ull));
    hesusb::Audit157 a,b;
    auto check=[&](hesusb::Audit157 &audit,bool mapped){
        return audit.verify(m,m.root(),m.events,mapped,m.transfer());
    };
    assert(check(a,true) && check(b,true));
    m.table[3][1]^=4096;
    assert(!check(b,true) && b.bad==0x1601);
    m.table[3][1]^=4096;
    assert(check(a,true));
    assert(t.update(bus-4096,8192,true,[](uint64_t,size_t){return true;}));
    assert(check(a,false) && a.checked==6144 && a.high==0x888888);
}
