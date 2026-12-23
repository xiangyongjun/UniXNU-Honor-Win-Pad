#include <IOKit/IOService.h>
#include <IOKit/IOLib.h>
#include <libkern/c++/OSNumber.h>
#include <libkern/c++/OSBoolean.h>
#include "HesBoard.h"
#include "TouchLid.h"
extern "C" {
IOService *native_hid_input_allocate();
IOService *native_hid_touch_allocate();
volatile uint32_t native_touch_seq,native_touch_count,native_touch_hid_reports;
volatile int native_touch_xs[12], native_touch_ys[12], native_touch_ids[12];
bool native_hid_input_requested() {return false;}
#ifdef HES_GOODIX
void hes_record(const char *);
// The user event driver may be republished after login. Repair only
// properties which changed, on this device's own interface and driver.
static bool pairNumber(IORegistryEntry *node,const char *key,unsigned value){
    auto obj=node->copyProperty(key);
    auto number=OSDynamicCast(OSNumber,obj);
    bool ok=number && number->unsigned32BitValue()==value;
    OSSafeReleaseNULL(obj);
    return ok || node->setProperty(key,(unsigned long long)value,32);
}
static bool pairObject(IORegistryEntry *node,const char *key,OSObject *value){
    auto obj=node->copyProperty(key);
    bool ok=obj && obj->isEqualTo(value);
    OSSafeReleaseNULL(obj);
    return ok || node->setProperty(key,value);
}
static bool publishPair(IORegistryEntry *node,OSObject *uuid,OSObject *container){
    return pairObject(node,"Built-In",kOSBooleanTrue) &&
        pairObject(node,"DisplayIntegrated",kOSBooleanTrue) &&
        pairObject(node,"DigitizerCollectionDispatch",kOSBooleanTrue) &&
        pairNumber(node,"PrimaryUsagePage",13) && pairNumber(node,"PrimaryUsage",4) &&
        pairObject(node,"displayUUID",uuid) && pairObject(node,"kUSBContainerID",container);
}
static bool pairDisplay(IORegistryEntry *entry,IOService *device,unsigned depth){
    if(!depth)return false;
    auto it=entry->getChildIterator(gIOServicePlane);
    if(!it)return false;
    bool found=false;
    while(auto obj=it->getNextObject()){
        auto child=OSDynamicCast(IORegistryEntry,obj);
        if(!child)continue;
        if(child->metaCast("IOHIDEventService") || child->metaCast("IOHIDEventDriver")){
            auto uuid=device->copyProperty("displayUUID");
            auto container=device->copyProperty("kUSBContainerID");
            found=uuid && container &&
                (!entry->metaCast("IOHIDInterface") || publishPair(entry,uuid,container)) &&
                publishPair(child,uuid,container);
            OSSafeReleaseNULL(container);
            OSSafeReleaseNULL(uuid);
        }else found=pairDisplay(child,device,depth-1);
        if(found)break;
    }
    it->release();
    return found;
}
void native_hid_live_checkpoint(IOService *s){
    if(!s || !pairDisplay(s,s,4))return;
    static unsigned reported;
    if(!__atomic_exchange_n(&reported,1u,__ATOMIC_RELAXED))hes_record("MARK THP PAIRED");
}
#else
void native_hid_live_checkpoint(IOService *) {}
#endif
void native_hid_input_observed(unsigned stage,int status) {
    if(stage>=4 && status) IOLog("HES HID stage %u status %x\n",stage,status);
}
}
static IOService *input;
static IOLock *gate;
template<class F> struct Sink {
    F fn=nullptr;
    IOService *ctx=nullptr;
    void set(F f,void *p) {
        IOLockLock(gate);
        fn=f; ctx=static_cast<IOService *>(p);
        IOLockUnlock(gate);
    }
    template<class... Args> bool send(Args... args) {
        if(!gate) return false;
        IOLockLock(gate);
        auto f=fn; auto p=ctx;
        if(p) p->retain();
        IOLockUnlock(gate);
        if(f && p) f(p,args...);
        if(p) p->release();
        return f && p;
    }
};
using Touch=void(*)(void *);
using Keys=void(*)(void *,uint32_t);
static Sink<Touch> touch;
static Sink<Keys> keys;
extern "C" void native_touch_set_sink(Touch f,void *p) {touch.set(f,p);}
extern "C" void native_buttons_set_sink(Keys f,void *p) {keys.set(f,p);}
extern "C" bool hes_send_buttons(unsigned mask) {return keys.send(mask&14u);}
// One serialized, thread-context producer. Input is a decoded THP contact set.
extern "C" bool hes_touch_frame(const HesFinger *f,unsigned n) {
    if(!input || !hes::valid(f,n)) return false;
    // Sheng TouchProbe.cpp suppresses idle frames before notifying the HID sink.
    // Commit only after notification so a detached sink cannot swallow tip-up.
    static bool hadContacts=false;
    bool next=hadContacts;
    if(!touch_should_publish(int(n),&next))return true;
    __atomic_add_fetch(&native_touch_seq,1,__ATOMIC_SEQ_CST);
    native_touch_count=n;
    for(unsigned i=0;i<n;i++) {
        native_touch_ids[i]=f[i].id;
        native_touch_xs[i]=f[i].x;
        native_touch_ys[i]=f[i].y;
    }
    __atomic_add_fetch(&native_touch_seq,1,__ATOMIC_RELEASE);
    if(!touch.send())return false;
    hadContacts=next;
    return true;
}
extern "C" bool hes_start_input() {
    if(input) return true;
    if(!gate) gate=IOLockAlloc();
    auto parent=IOService::getResourceService();
    if(!gate || !parent) return false;
#ifdef HES_GOODIX
    // Late desktop startup. Prefer the published HID resource without waiting.
    OSDictionary *match=IOService::serviceMatching("IOHIDResource");
    IOService *resource=match ? IOService::copyMatchingService(match) : nullptr;
    OSSafeReleaseNULL(match);
    if(resource) parent=resource;
    hes_record(resource ? "MARK THP PARENT HID" : "MARK THP PARENT FALLBACK");
#endif
    auto s=native_hid_input_allocate();
    bool attached=false;
    bool started=s && s->init() && (attached=s->attach(parent)) && s->start(parent);
    if(!started && attached) s->detach(parent);
#ifdef HES_GOODIX
    OSSafeReleaseNULL(resource);
#endif
    if(started) {
        input=s;
        s->registerService();
        return true;
    }
    OSSafeReleaseNULL(s);
    return false;
}

// Serialized board startup. A keyboard-only service may already be active.
// Reuse its digitizer if present, otherwise attach a touch-only collection.
extern "C" IOService *native_hid_touch_allocate();
extern "C" bool hes_start_digitizer(){
    if(!hes_start_input())return false;
    IOLockLock(gate);
    bool bound=touch.fn && touch.ctx;
    IOLockUnlock(gate);
    if(bound)return true;
    static IOService *digitizer;
    if(digitizer)return false;
    auto parent=IOService::getResourceService();
    auto s=native_hid_touch_allocate();
    bool attached=false;
    if(parent && s && s->init() && (attached=s->attach(parent)) && s->start(parent)){
        IOLockLock(gate);
        bound=touch.fn && touch.ctx==s;
        IOLockUnlock(gate);
        if(bound){digitizer=s;s->registerService();return true;}
        s->stop(parent);
    }
    if(attached)s->detach(parent);
    OSSafeReleaseNULL(s);
    return false;
}
