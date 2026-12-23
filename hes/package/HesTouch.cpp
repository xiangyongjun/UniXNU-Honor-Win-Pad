#include "HesTouch.h"
static hes::TouchA decoder;
extern "C" bool hes_touch_event(unsigned type,unsigned code,int32_t value) {
    auto result=decoder.push(type,code,value);
    if(result==hes::TouchA::More) return true;
    bool delivered=hes_touch_frame(decoder.points,decoder.count);
    decoder.consume();
    return delivered && result==hes::TouchA::Frame;
}
extern "C" void hes_touch_cancel() {
    decoder={};
    hes_touch_frame(nullptr,0);
}
