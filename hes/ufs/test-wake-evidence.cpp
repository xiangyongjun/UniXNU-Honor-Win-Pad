#include <initializer_list>
#include "wake_evidence.h"
#include <cassert>
using W=hesufs::WakeEvidence;
int main(){
    for(unsigned is : {0x20u,0x400u,0x420u}){
        W w;
        assert(w.begin(true,true,is)==W::stale);
        assert(w.sample(true,0x420,0,0x10f)==W::stale);
    }
    W skip;
    assert(skip.begin(true,false,0)==W::skipped);
    assert(skip.sample(true,0x420,0,0x10f)==W::skipped);
    for(unsigned status=0;status<8;status++){
        for(unsigned split=0;split<2;split++){
            W w;
            assert(w.begin(true,true,0)==W::pending);
            if(split)assert(w.sample(true,0x400,0,15)==W::awaitingExit);
            assert(w.sample(true,split?0x20:0x420,0,15|(status<<8))==
                   (status>2?W::failed:W::observedExit));
            assert(w.sample(false,0,0,0)==W::ownershipLost);
        }
    }
    W timeout;
    timeout.begin(true,true,0);
    timeout.sample(true,0x400,0,0x10f);
    assert(timeout.expire()==W::timedOut);
    assert(timeout.sample(true,0x20,0,0x10f)==W::timedOut);
    W bad;
    bad.begin(true,true,0);
    assert(bad.sample(true,0x420,1,15)==W::failed);
    W early;
    early.begin(true,true,0);
    assert(early.sample(true,0x20,0,15)==W::invalid);
}
