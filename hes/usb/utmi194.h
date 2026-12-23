#pragma once
#include <stdint.h>
namespace hesusb {
// YLP 181cf dwc3-qcom.c clock selection. Caller must own the wrapper,
// with clocks running, controller stopped and SuperSpeed PHY disconnected.
// Backend performs ordered device accesses and a masked compare before writing.
struct Utmi194 {
    static constexpr uint32_t offset=0xf8808, select=9, disable=256;
    enum Result { denied, invalid, ready, uncertain };
    template<class Backend> static Result configure(Backend &io){
        return transition(io,select);
    }
    // Restore only an exact snapshot from an idle, exclusively owned wrapper.
    template<class Backend> static Result restore(Backend &io,uint32_t saved){
        if(saved&(select|disable))return invalid;
        return transition(io,0,saved);
    }
private:
    template<class Backend> static Result transition(Backend &io,uint32_t target,uint32_t saved=0){
        if(!io.exclusiveHsPeripheral())return denied;
        uint32_t word=io.read(offset);
        if(word==~0u || (word&disable))return invalid;
        auto stable=[&](){
            return io.exclusiveHsPeripheral() && io.read(offset)==word;
        };
        if(!stable())return invalid;
        if(!target && (word&~select)!=saved)return invalid;
        const uint32_t current=word&select;
        if(current==target)return ready;
        if(current && current!=select)return invalid;
        const uint32_t states[]={disable|current,disable|target,target};
        for(unsigned i=0;i<3;i++){
            auto next=(word&~(select|disable))|states[i];
            if(!stable() || !io.replace(offset,word,next)){
                io.quarantine();
                return uncertain;
            }
            word=next;
            if(!stable() || (i<2 && !io.delayUs(100,1000))){
                io.quarantine();
                return uncertain;
            }
        }
        return ready;
    }
};
}
