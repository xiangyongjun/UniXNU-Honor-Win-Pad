#pragma once
#include <stdint.h>
namespace hesufs {
// Supplied by the controller registry under its owner lock. The SMMU
// registry and the controller have independent lifetimes.
struct ControllerRecord {
    uintptr_t page, owner;
    uint64_t generation;
    bool firmwareReleased, lockHeld, exclusive;
    unsigned transfers, tasks, uic, callbacks, pendingIrqs;
};
class ControllerOwner {
public:
    using Inspect=bool (*)(void *,ControllerRecord &);
private:
    void *source=nullptr;
    Inspect inspect=nullptr;
    uintptr_t page=0,owner=0;
    uint64_t generation=0;
    bool attempted=false,revoked=false;
    bool current(ControllerRecord &r) {
        if(!inspect || revoked)return false;
        if(!inspect(source,r) || r.page!=page || r.owner!=owner ||
           r.generation!=generation || !r.firmwareReleased || !r.lockHeld || !r.exclusive){
            revoked=true;
            return false;
        }
        return true;
    }
    static bool idle(const ControllerRecord &r){
        return !(r.transfers || r.tasks || r.uic || r.callbacks || r.pendingIrqs);
    }
public:
    bool bind(void *context, Inspect fn,uintptr_t mapped,uintptr_t claimant,uint64_t epoch){
        if(attempted || !context || !fn || !mapped || (mapped&4095) || !claimant || !epoch)
            return false;
        attempted=true;
        source=context;inspect=fn;page=mapped;owner=claimant;generation=epoch;
        ControllerRecord r{};
        return current(r);
    }
    bool held(){ControllerRecord r{};return current(r);}
    template<class Read> bool quiet(Read read){
        ControllerRecord a{},b{};
        if(!current(a) || !idle(a))return false;
        for(unsigned n=0;n<4;++n){
            const auto busy=read(n%2?0x78:0x58);
            // A busy doorbell must not hide a concurrent ownership loss.
            if(!current(b) || !idle(b) || busy)return false;
        }
        return true;
    }
};
}
