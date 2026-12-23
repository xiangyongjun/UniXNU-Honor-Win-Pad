#pragma once
#include "../ufs/wired.h"
#include "trial189.h"
#include "../ufs/apps193.h"
namespace hesusb {
// All pages remain CPU-private. No callback may publish these mappings.
template<class K> class Trial192 {
    hesufs::Wired<K> mem;
    hesufs::Tables t;
    uint8_t *root=nullptr,*data=nullptr;
    static constexpr uint64_t bus=Trb162::bus-4096;
    static_assert(bus>=0x90000000ULL && bus+8192<=0xf0000000ULL &&
                  !(bus&4095) && bus+8191==hesufs::Usb152::lastUsbByte,
                  "HES USB event and TRB pages must fit the DT aperture");
    void clear(){
        if(data){__builtin_memset(data,0,8192);mem.unpin(data,8192);data=nullptr;}
        if(root){mem.unpin(root,16384);root=nullptr;}
    }
public:
    unsigned step=0;
    Trial192()=default;
    Trial192(const Trial192&)=delete;
    Trial192& operator=(const Trial192&)=delete;
    ~Trial192(){clear();}
    template<class Check,class Probe>
    bool runPinned(Check check,Audit157 &audit,Probe probe){
        if(step || root)return false;
        root=mem.buildRoot(t,bus);
        if(!root)return false;
        step=1;
        data=mem.pin(8192);
        bool ok=false;
        if(data){
            uint64_t a=0,b=0;
            auto verify=[&](bool mapped){return audit.verify(mem,root,data,mapped,data+4096);};
            if(t.hesGeometry() && mem.physical(data,a) && mem.physical(data+4096,b) &&
               t.mapCoherentRW(bus,a) && t.mapCoherentRW(bus+4096,b)){
                step=2;
                if(verify(true)){
                    step=3;
                    uint32_t words[10]={0,0,audit.pass,audit.checked,audit.high};
                    Replay189 io{reinterpret_cast<volatile uint32_t*>(data),
                        *reinterpret_cast<Trb162::Page*>(data+4096),Report154(words,192)};
                    Session161 session;
                    if(session.run(io,io.ring,32)==Session161::delivered && io.released &&
                       io.commands==19 && io.pos==28 && session.events==28){
                        step=4;
                        ok=check() && verify(true);
                        for(unsigned i=0;ok && i<4096;i++)ok=!data[i];
                        if(ok){
                            probe(uint32_t(bus),[&](Audit157 &post){
                                return post.verify(mem,root,data,true,data+4096);
                            },io.transfer);
                            for(unsigned i=0;ok && i<4096;i++)ok=!data[i];
                            if(ok)step=5;
                        }
                    }
                }
            }
        }
        return ok;
    }
    // Called under the external domain lock, after Start152::observe returns.
    // The owner cannot supply a detached page list or skip the final audit.
    bool finishOwned(Audit157 &audit, hesufs::Start152 &start, hesufs::Registry &owner,
                     hesufs::Usb152::Handoff handoff, uintptr_t domain, uint64_t epoch,
                     hesufs::Platform192::Held held){
        return finish(audit,[&](const uint64_t (&pages)[6]){
            return hesufs::Apps193::usb(start,owner,handoff,domain,epoch,held,pages)
                ==hesufs::Apps193::checked;
        });
    }
    template<class Inspect> bool finish(Audit157 &audit,Inspect inspect){
        // Only the outer finish owns cleanup. A callback may re-enter while
        // the trial or its post-lock inspection still needs all six pages.
        if(step!=5 || !root || !data)return false;
        step=6;
        auto check=[&](){
            auto copy=audit;
            copy.pass=1;
            return copy.verify(mem,root,data,true,data+4096);
        };
        // The callback may hold another reference to audit. Preserve the
        // original identities independently of both callback and audit.
        uint64_t original[6], snapshot[6];
        for(unsigned i=0;i<6;i++)original[i]=snapshot[i]=audit.saved[i];
        const auto &pages=snapshot;
        bool ok=check() && inspect(pages) && check();
        for(unsigned i=0;i<6;i++){
            if(original[i]!=audit.saved[i] || original[i]!=snapshot[i])ok=false;
        }
        uint64_t out=0;
        if(!t.update(bus,8192,true,[](uint64_t,size_t){return true;}) ||
           t.translateRW(bus,out) || t.translateRW(bus+4096,out) ||
           !audit.verify(mem,root,data,false,data+4096))ok=false;
        clear();
        if(!ok || !mem.empty())return false;
        step=7;return true;
    }
};
}
