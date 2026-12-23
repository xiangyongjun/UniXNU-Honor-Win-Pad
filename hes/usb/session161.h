#pragma once
#include "control160.h"
#include "event154.h"

namespace hesusb {
// One previously attached, coherent ring, starting at offset zero. The caller
// owns the controller lock throughout. No new transfers after a failed batch.
class Session161 {
    EventRing ring;
    Control160 control;
    bool used=false;
public:
    enum Result { refused, timeout, delivered, malformed, transferError, lost };
    Result result=refused;
    bool quarantined=false;
    unsigned events=0, resets=0;
    Session161()=default;
    Session161(const Session161&)=delete;

    // io owns the mapping and the EP0 transfer state. onEndpoint must
    // qualify completions by direction and phase, and copy SETUP before reuse.
    template<class IO> Result run(IO &io,const volatile uint32_t *page,unsigned ticks){
        if(used || !page || (uintptr_t(page)&4095) || !ticks || ticks>10000)return refused;
        used=true;
        auto quarantine=[&](){
            quarantined=true;
            io.retain();
            return result=lost;
        };
        if(!io.owns(page))return quarantine();
        result=timeout;
        bool connected=false;
        for(unsigned t=0;t<ticks;t++){
            if(!io.owns(page))return quarantine();
            auto count=io.count();
            io.acquire();
            EventRing::Batch batch{};
            unsigned start=ring.position();
            // Validate every word before dispatch. Delay the hardware ACK
            // until all events are consumed so the producer cannot reuse them.
            auto state=ring.poll(page,count,batch,[](unsigned){return true;});
            if(state==EventRing::consumed){
                bool done=false;
                for(unsigned i=0;i<batch.words;i++){
                    if(!io.owns(page))return quarantine();
                    uint32_t w=page[((start/4)+i)%1024];
                    ++events;
                    if(w&1){
                        unsigned kind=(w>>8)&15;
                        if(kind==0 || kind==1){
                            connected=done=false;
                            control.reset();
                            if(kind==1)++resets;
                            if(!io.cancel()){result=transferError;break;}
                        }else if(kind==2){
                            if(connected || !io.connect()){result=transferError;break;}
                            connected=true;
                        }
                    }else if(!connected || ((w>>1)&31)>1 ||
                             !io.onEndpoint(w,control,done)){
                        result=transferError;break;
                    }
                }
                if(result==transferError)break;
                if(!io.owns(page))return quarantine();
                io.releaseFence();
                if(!io.ack(count)){result=transferError;break;}
                if(done && control.config==1){result=delivered;break;}
            }else if(state!=EventRing::empty){result=malformed;break;}
            io.waitOneMs();
        }
        control.reset();
        // halt must drain pending events within its budget, detach must
        // synchronize the device TLB. Never release on uncertain ownership.
        if(!io.owns(page) || !io.halt(100) || !io.owns(page) ||
           !io.detachAndSync(100))return quarantine();
        io.freeDetached();
        return result;
    }
};
}
