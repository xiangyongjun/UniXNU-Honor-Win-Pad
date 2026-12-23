#pragma once
// Host-only memory fixture. No device or file writes.
#include "store_callbacks.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <map>
#include <vector>
using namespace hesstore;
struct Sim {
    std::map<uint64_t,std::array<uint8_t,4096>> data;
    unsigned writes=0, failAt=0;
    void check(uint64_t b,unsigned n) {
        assert(n && n<=8 && b>=first && b+n<=end-reserve);
    }
    bool read(uint64_t b,unsigned n,uint8_t *p) {
        check(b,n);
        for(unsigned i=0;i<n;i++){
            const auto it=pending.find(b+i);
            const auto &page=it==pending.end()?data[b+i]:it->second;
            memcpy(p+4096*i,page.data(),4096);
        }
        return true;
    }
    bool writeFua(uint64_t b,unsigned n,const uint8_t *p) {
        check(b,n);
        if(++writes==failAt) return false;
        for(unsigned i=0;i<n;i++) memcpy(data[b+i].data(),p+4096*i,4096);
        return true;
    }
    decltype(data) pending;
    bool failSync=false;
    unsigned flushes=0;
    bool execute(const Command &cmd,unsigned bytes,uint8_t *dst,const uint8_t *src,Completion &result){
        auto p=cmd.bytes;
        assert(p[0]==1 && !p[2] && !p[3]);
        result.ocs=0;
        result.response[0]=0x21;
        if(p[16]==0x35){
            assert(!bytes && !dst && !src && !p[1]);
            if(failSync) return false;
            for(auto &entry:pending) data[entry.first]=entry.second;
            pending.clear();
            ++flushes;
            return true;
        }
        unsigned n=p[24];
        uint64_t lba=0;
        for(int i=18;i<=21;++i)lba=lba*256+p[i];
        assert(bytes==4096*n && bytes==256u*p[14]+p[15]);
        if(src){
            assert(!dst && p[16]==0x2a && p[1]==32);
            if(!p[17]){
                check(lba,n);
                for(unsigned i=0;i<n;i++) memcpy(pending[lba+i].data(),src+4096*i,4096);
                return true;
            }
            assert(p[17]==8);
            return writeFua(lba,n,src);
        }
        assert(dst && p[16]==0x28 && !p[17] && p[1]==64);
        return read(lba,n,dst);
    }
};
