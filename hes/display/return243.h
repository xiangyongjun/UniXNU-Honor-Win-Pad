#pragma once
// One diagnostic boot, one owner. No timeout retry after a cancelled request.
struct Return243 {
    enum : unsigned { waiting, normal, fallback, finished };
    unsigned owner=waiting;
    bool claim(unsigned who){
        unsigned expected=waiting;
        return __atomic_compare_exchange_n(&owner,&expected,who,false,
                                           __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
    }
    void finish(){__atomic_store_n(&owner,finished,__ATOMIC_RELEASE);}
    bool done(){return __atomic_load_n(&owner,__ATOMIC_ACQUIRE)==finished;}
};
