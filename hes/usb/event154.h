#pragma once
#include <stdint.h>
#include "../ufs/wired.h"

namespace hesusb {
// DWC3 event buffer 0. Only the fixed, single-word subset is supported.
// The caller serializes consumers, fences coherent reads after GEVNTCOUNT
// and supplies an acknowledgement for the exact number of bytes consumed.
class EventRing {
    static constexpr unsigned bytes=4096;
    unsigned offset=0;
public:
    struct Batch {
        unsigned words=0, devices=0, endpoints=0, last=0;
    };
    enum Result { empty, consumed, invalidCount, unsupported, overflow, busError, failedAck };
    unsigned position() const {return offset;}
    template<class Ack>
    Result poll(const volatile uint32_t *page, uint32_t raw, Batch &out, Ack ack){
        out={};
        // No interrupt moderation or EHB handling in this consumer.
        if(!page || (uintptr_t(page)&4095) || (raw & ~0xfffcu) || raw>bytes)
            return invalidCount;
        if(!raw)return empty;
        Batch b{};
        for(unsigned n=0;n<raw;n+=4){
            uint32_t v=page[((offset+n)&(bytes-1))/4];
            if(v&1){
                if((v&255)!=1)return unsupported;
                unsigned kind=(v>>8)&15;
                if(kind==11)return overflow;
                if(kind==9)return busError;
                if(kind==5 || kind==8 || kind>10)return unsupported;
                b.devices|=1u<<kind;
            }else{
                unsigned ep=(v>>1)&31, kind=(v>>6)&15;
                if(kind!=1 && kind!=2 && kind!=3 && kind!=7)return unsupported;
                if((kind==1 || kind==2) && (v&0x1000))return busError;
                b.endpoints|=1u<<ep;
            }
            ++b.words;
            b.last=v;
        }
        if(!ack(raw))return failedAck;
        offset=(offset+raw)&(bytes-1);
        out=b;
        return consumed;
    }
};

// Rehearsal on a new private event page. The page table is never attached,
// so neither MMIO writes nor device TLB maintenance are appropriate here.
struct EventTrial154 {
    unsigned step=0;
    template<class K,class Check> bool run(Check check){
        return audited<K>(check,[](auto &,auto,auto,bool){return true;});
    }
    template<class K,class Check,class Audit> bool audited(Check check,Audit audit){
        hesufs::Wired<K> mem;
        hesufs::Tables t;
        constexpr uint64_t io=0xa0000000;
        auto root=mem.buildRoot(t,io);
        if(!root)return false;
        step=1;
        auto page=mem.pin(4096);
        uint64_t pa=0,translated=0;
        bool ok=false;
        if(page && t.hesGeometry() && mem.physical(page,pa) && t.mapCoherentRW(io,pa)){
            step=2;
            auto stable=[&](){
                uint64_t p=0;
                for(unsigned i=0;i<4;i++)
                    if(!mem.physical(root+i*4096,p) || p!=t.tablePage(i))return false;
                return mem.physical(page,p) && p==pa && t.translateRW(io,translated) &&
                       translated==pa && !t.translateRW(io+4096,translated);
            };
            auto words=reinterpret_cast<volatile uint32_t*>(page);
            EventRing ring;
            EventRing::Batch b{};
            if(stable() && audit(mem,root,page,true)){
                step=3;
                // Software input only: reset, connect done, EP0 transfer complete.
                words[0]=0x101; words[1]=0x201; words[2]=0x40;
                unsigned acked=0;
                auto result=ring.poll(words,12,b,[&](unsigned n){acked+=n;return true;});
                words[0]=0; words[1]=0; words[2]=0;
                if(result==EventRing::consumed && acked==12 && ring.position()==12 &&
                   b.words==3 && b.devices==6 && b.endpoints==1 && b.last==0x40){
                    step=4;
                    ok=check() && stable() && audit(mem,root,page,true);
                    for(unsigned i=0;ok && i<1024;i++)ok=words[i]==0;
                    if(ok)step=5;
                }
            }
            if(!t.update(io,4096,true,[](uint64_t,size_t){return true;}) ||
               t.translateRW(io,translated))ok=false;
            if(ok && !audit(mem,root,page,false))ok=false;
            if(ok)step=6;
        }
        if(page)mem.unpin(page,4096);
        mem.unpin(root,16384);
        if(!mem.empty() || !ok)return false;
        step=7;
        return true;
    }
};
}
