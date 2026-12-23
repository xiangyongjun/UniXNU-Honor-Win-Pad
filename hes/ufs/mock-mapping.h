#pragma once
#include "mapping.h"
#include <cassert>
using namespace hesufs;
struct Ops {
    alignas(4096) uint8_t data[28*4096];
    uint64_t map[28]={};
    unsigned pages=0,live=0,fail=99,held=0;
    bool drain=true;
    uint8_t *pin(size_t length){
        auto p=data+pages*4096;pages+=length/4096;return p;
    }
    uint64_t reserveIova(size_t length){return 0x100000000ULL+pages*4096-length;}
    bool physical(uint8_t *ptr,uint64_t &pa){pa=0x80000000ULL+2*(ptr-data);return true;}
    unsigned index(uint64_t bus){return unsigned((bus-0x100000000ULL)/4096);}
    bool mapCoherentRW(uint64_t bus,uint64_t pa){
        unsigned i=index(bus);if(i==fail)return false;
        assert(i<28 && !map[i]);map[i]=pa;live++;return true;
    }
    bool commit(uint64_t,size_t){return fail!=30;}
    bool active(const Domain &){return fail!=31;}
    bool translateRW(uint64_t bus,uint64_t &pa){pa=map[index(bus)];return true;}
    bool publishCoherent(const Memory &){return live==28;}
    bool unmapAndDrain(uint64_t bus,size_t length){
        if(!drain)return false;
        for(size_t j=0;j<length/4096;j++){
            auto &entry=map[index(bus)+j];assert(entry);entry=0;live--;
        }
        return true;
    }
    void unpin(uint8_t *,size_t length){pages-=length/4096;}
    void freeIova(uint64_t,size_t){}
    void quarantine(Region &,size_t){held++;}
};
