#include "phy194.h"
#include <cassert>
using P=hesusb::Phy194;
struct Board {
    unsigned fail,step=0,live=0;
    bool isolated=false;
    bool test(unsigned expected){assert(step++==expected);return expected!=fail;}
    bool exclusiveKaanapali(){return test(P::denied);}
    bool acquire(unsigned expected){if(!test(expected))return false;live++;return true;}
    bool suppliesOn(){return acquire(P::supplies);}
    bool repeaterReady(){return acquire(P::repeater);}
    bool clockOn(){return acquire(P::clock);}
    bool delayUs(unsigned lo,unsigned hi){
        if(lo==1500){assert(hi==2000);return test(P::settle);}
        assert(lo==100 && hi==150);return test(P::hold);
    }
    bool reset(bool on){return test(on?P::assertReset:P::releaseReset);}
    bool verifySetup(){return test(P::setup);}
    bool verifyFsel(){return test(P::frequency);}
    bool verifyOverrides(){return test(P::overrides);}
    bool verifyResetTable(){return test(P::resetTable);}
    void quarantine(){isolated=true;}
    void clockOff(){assert(isolated && live==3);--live;}
    void repeaterOff(){assert(live==2);--live;}
    void suppliesOff(){assert(live==1);--live;}
};
int main(){
    for(unsigned i=0;i<=P::ready;i++){
        Board b{i};
        assert(P::init(b)==i);
        assert(b.live==(i==P::ready?3u:0u));
        assert(b.isolated==(i>=P::settle && i<P::ready));
    }
}
