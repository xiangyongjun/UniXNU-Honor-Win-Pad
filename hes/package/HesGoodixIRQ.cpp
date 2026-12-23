#include "HesGoodix.h"
#include "HesTouch.h"
#include <IOKit/IOService.h>
#include <IOKit/IOWorkLoop.h>
#include <IOKit/IOInterruptEventSource.h>
#include <IOKit/IOTimerEventSource.h>
extern "C" bool hes_start_digitizer();
namespace {
hes::Goodix *panel;
IOWorkLoop *loop;
IOInterruptEventSource *irq;
IOTimerEventSource *watch;
void releaseStale(OSObject *,IOTimerEventSource *timer){
    if(timer==watch && panel && panel->active){
        panel->active=0;
        hes_touch_cancel();
    }
}
void touchReady(OSObject *,IOInterruptEventSource *source,int){
    if(!panel || irq!=source)return;
    // The controller exposes the latest matrix. Never replay a coalesced
    // interrupt count as multiple copies of the same contact report.
    watch->cancelTimeout();
    if(hes_goodix_irq(panel) && panel->active &&
       watch->setTimeoutMS(150)!=kIOReturnSuccess)releaseStale(nullptr,watch);
}
}
extern "C" void hes_stop_goodix(){
    if(!panel)return;
    irq->disable();
    watch->cancelTimeout();
    loop->removeEventSource(irq);
    loop->removeEventSource(watch);
    OSSafeReleaseNULL(irq);
    OSSafeReleaseNULL(watch);
    OSSafeReleaseNULL(loop);
    if(panel->active)hes_touch_cancel();
    panel->reset();
    panel=nullptr;
}
extern "C" bool hes_start_goodix(hes::Goodix *g,geni_spi *spi,IOWorkLoop *owner,IOService *provider,int index){
    if(panel || !g || !owner || !provider || index<0 || !g->configure(spi) || !hes_start_digitizer())return false;
    auto timer=IOTimerEventSource::timerEventSource(owner,releaseStale);
    if(!timer || owner->addEventSource(timer)!=kIOReturnSuccess){
        OSSafeReleaseNULL(timer);return false;
    }
    auto source=IOInterruptEventSource::interruptEventSource(owner,touchReady,provider,index);
    if(!source || owner->addEventSource(source)!=kIOReturnSuccess){
        owner->removeEventSource(timer);
        OSSafeReleaseNULL(timer);OSSafeReleaseNULL(source);return false;
    }
    owner->retain();
    loop=owner;watch=timer;irq=source;panel=g;
    irq->enable();
    return true;
}
