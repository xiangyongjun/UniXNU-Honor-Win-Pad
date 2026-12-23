// HES-W00 button polling. No GPIO configuration or PMIC write opcode.
#include "HesBoard.h"
#include <IOKit/IOLib.h>
extern "C" bool hes_send_buttons(unsigned);
static bool readPon(volatile uint32_t *channel,unsigned reg,uint8_t &value) {
    // Like IcelandButtonsProbe, issue EXT_READL on a dedicated observer.
    channel[0]=(1u<<27)|(reg<<4);
    __asm__ volatile("dsb sy" ::: "memory");
    for(unsigned i=0;i<100;i++) {
        unsigned status=channel[2];
        if(status&0xe) return false;
        if(status&1) {
            __asm__ volatile("dmb sy" ::: "memory");
            value=channel[6]&255;
            return true;
        }
        IODelay(1);
    }
    return false;
}
extern "C" bool hes_keys_init(HesKeys *k,volatile uint32_t *pon,
                              volatile const uint32_t *gpio,bool power) {
    if(!k) return false;
    *k={};
    uint8_t type=0;
    if(!pon || !gpio || !readPon(pon,4,type) || type!=1) return false;
    k->ponObserver=pon;
    k->gpio101InOut=gpio;
    k->power=power;
    return true;
}
extern "C" bool hes_keys_poll(HesKeys *k,uint64_t ms) {
    if(!k || !k->ponObserver || !k->gpio101InOut) return false;
    uint8_t pon=0;
    if(!readPon(k->ponObserver,0x10,pon)) {
        hes_keys_stop(k);
        return false;
    }
    k->debounce.update(hes::buttons(pon,*k->gpio101InOut&1,k->power),ms);
    if(k->debounce.stable!=k->delivered && hes_send_buttons(k->debounce.stable))
        k->delivered=k->debounce.stable;
    return true;
}
extern "C" void hes_keys_stop(HesKeys *k) {
    if(!k) return;
    if(k->delivered) hes_send_buttons(0);
    *k={};
}

#include <IOKit/IOWorkLoop.h>
#include <IOKit/IOTimerEventSource.h>
#include <kern/clock.h>
#include <mach/mach_time.h>
// One instance for a boot-resident board. Start and stop on the owning workloop.
static HesKeys session;
static IOTimerEventSource *timer;
static IOWorkLoop *loop;
static void tick(OSObject *,IOTimerEventSource *source) {
    uint64_t ns=0;
    absolutetime_to_nanoseconds(mach_absolute_time(),&ns);
    if(hes_keys_poll(&session,ns/1000000ull) && source->setTimeoutMS(5)!=kIOReturnSuccess)
        hes_keys_stop(&session);
}
extern "C" void hes_stop_keys() {
    if(timer) {
        timer->cancelTimeout();
        loop->removeEventSource(timer);
        OSSafeReleaseNULL(timer);
        OSSafeReleaseNULL(loop);
    }
    hes_keys_stop(&session);
}
extern "C" bool hes_start_keys(IOWorkLoop *owner,volatile uint32_t *pon,
                               volatile const uint32_t *gpio,bool power) {
    if(timer || !owner || !hes_start_input() || !hes_keys_init(&session,pon,gpio,power)) return false;
    auto source=IOTimerEventSource::timerEventSource(owner,tick);
    if(!source || owner->addEventSource(source)!=kIOReturnSuccess) {
        OSSafeReleaseNULL(source);
        hes_keys_stop(&session);
        return false;
    }
    owner->retain();
    loop=owner;
    timer=source;
    if(timer->setTimeoutMS(5)==kIOReturnSuccess) return true;
    hes_stop_keys();
    return false;
}
