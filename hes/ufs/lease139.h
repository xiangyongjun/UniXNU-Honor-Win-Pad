#pragma once
#include "handoff138.h"
#include "wired.h"
namespace hesufs {
// Only serializes cooperating HES clients. Not a firmware or OS grant.
class Slot139 {
    uintptr_t owner=0;
public:
    bool take(uintptr_t token){
        uintptr_t old=0;
        return token && __atomic_compare_exchange_n(&owner,&old,token,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
    }
    bool owns(uintptr_t token)const{return token && __atomic_load_n(&owner,__ATOMIC_ACQUIRE)==token;}
    bool drop(uintptr_t token){
        return token && __atomic_compare_exchange_n(&owner,&token,uintptr_t(0),false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
    }
};
template<class K> class Lease139 {
    Slot139 &slot;
    Tables t;
    Wired<K> mem;
    uint8_t *root=nullptr;
    uintptr_t token()const{return uintptr_t(this);}
    bool check()const{
        if(!slot.owns(token()) || !root)return false;
        for(unsigned i=0;i<4;i++){
            uint64_t pa=0;
            if(!mem.physical(root+i*4096,pa)||pa!=t.tablePage(i))return false;
        }
        return true;
    }
    bool close(){
        if(root){mem.unpin(root,16384);root=nullptr;}
        return slot.drop(token()) && mem.empty();
    }
public:
    explicit Lease139(Slot139 &s):slot(s){}
    ~Lease139(){if(slot.owns(token()))close();}
    unsigned step(unsigned pass,uint32_t fw,const Bank138 &b,unsigned delta){
        if(fw!=0x13908 || b.stage!=8 || b.flags || b.refs || b.mode!=0xe0 ||
           b.attr!=0x100ff || b.fsr!=0x400 || delta)return 1;
        if(pass==1){
            if(!slot.take(token()))return 2;
            root=mem.buildRoot(t,0xa0000000);
            if(!root){close();return 3;}
        }
        if(!check())return 4;
        if(slot.take(token()+1) || slot.drop(token()+1))return 5;
        if(pass==1)return 7;
        return close()?8:6;
    }
};

// Exercise only the local slot and private pages. Never install the root.
template<class K, class Sample>
unsigned rehearse139(Slot139 &slot, uint32_t release, const Bank138 &first, Sample sample) {
    Lease139<K> lease(slot);
    unsigned result = lease.step(1, release, first, 0);
    if (result != 7) return result;
    Bank138 second = sample();
    if (second.stage != 8 || second.smr != first.smr || second.route != first.route)
        return 9;
    return lease.step(2, release, second, 0);
}
}
