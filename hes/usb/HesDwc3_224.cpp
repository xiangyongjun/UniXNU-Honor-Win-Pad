// SPDX-License-Identifier: BSD-2-Clause-Patent
// HES-W00 device-side provider. No endpoint programming or IRQ routing here.
#include <IOKit/IOService.h>
#include <IOKit/IOPlatformExpert.h>
#include <IOKit/IODeviceMemory.h>
#include <IOKit/IOMemoryDescriptor.h>
#include <libkern/c++/OSArray.h>
#include <libkern/c++/OSData.h>

extern "C" unsigned hes_attach_xdci(IOService *);
#include <IOKit/IOInterruptController.h>
#include <IOKit/IOInterruptEventSource.h>
#include <IOKit/IOWorkLoop.h>
// Publish an immutable diagnostic callback for the lifetime of this boot.
extern "C" IOReturn armcpu_spi_share(uint32_t,void(*)(void*),void*);
extern "C" IOReturn armcpu_spi_mask(uint32_t,bool);
extern "C" unsigned hes_start_result217();
extern "C" unsigned hes_gic_test223();
static unsigned hw224,armed224;
static IOInterruptHandler action224;
static IOService *target224;
static IOInterruptEventSource *source224;
static bool creating224;
static void interrupt224(void*){
    if(!__atomic_exchange_n(&armed224,0u,__ATOMIC_ACQ_REL))return;
    __atomic_fetch_or(&hw224,32u,__ATOMIC_RELAXED);
    action224(source224,nullptr,target224,0);
}
static void hwReceive224(OSObject *t,IOInterruptEventSource *sender,int count){
    if(sender!=source224 || t!=target224)return;
    sender->disable();
    if(count>0)__atomic_fetch_or(&hw224,64u,__ATOMIC_RELEASE);
}
extern "C" unsigned finish224(){
    unsigned bits=__atomic_load_n(&hw224,__ATOMIC_ACQUIRE);
    if(bits&8){
        __atomic_store_n(&armed224,0u,__ATOMIC_RELEASE);
        if(armcpu_spi_mask(165,true)==kIOReturnSuccess)__atomic_fetch_or(&hw224,128u,__ATOMIC_RELAXED);
    }
    return __atomic_load_n(&hw224,__ATOMIC_ACQUIRE);
}
static unsigned calls224;
class HesUsbIrq224 : public IOInterruptController {
    OSDeclareDefaultStructors(HesUsbIrq224)
public:
    IOReturn getInterruptType(IOService *nub,int source,int *type) override {
        if(!nub || source!=0 || !type)return kIOReturnBadArgument;
        auto list=OSDynamicCast(OSArray,nub->getProperty("IOInterruptSpecifiers"));
        auto spec=list?OSDynamicCast(OSData,list->getObject(0)):nullptr;
        uint32_t id=0;
        if(!spec || spec->getLength()!=sizeof(id))return kIOReturnNoInterrupt;
        __builtin_memcpy(&id,spec->getBytesNoCopy(),sizeof(id));
        if(id!=165)return kIOReturnNoInterrupt;
        *type=kIOInterruptTypeLevel;
        return kIOReturnSuccess;
    }
    IOReturn registerInterrupt(IOService *n,int s,void *t,IOInterruptHandler h,void *r) override {
        if(creating224 && n && t && !s && h && !r && !callback && !action224){
            target224=n;source224=static_cast<IOInterruptEventSource*>(t);action224=h;owner=n;callback=h;
            return kIOReturnSuccess;
        }
        if(s || n!=t || !n || !h || r!=&calls224 || callback)return kIOReturnUnsupported;
        owner=n;callback=h;enabled=false;return kIOReturnSuccess;
    }
    IOReturn unregisterInterrupt(IOService *n,int s) override {
        if(s || !callback || owner!=n)return kIOReturnNoInterrupt;
        if(action224){
            if(__atomic_load_n(&hw224,__ATOMIC_ACQUIRE)&8)return kIOReturnUnsupported;
            source224=nullptr;target224=nullptr;action224=nullptr;
        }
        enabled=false;callback=nullptr;owner=nullptr;return kIOReturnSuccess;
    }
    IOReturn enableInterrupt(IOService *n,int s) override {
        if(s || !callback || owner!=n)return kIOReturnNoInterrupt;
        if(action224){
            if((__atomic_load_n(&hw224,__ATOMIC_ACQUIRE)&0x218)!=0x208)return kIOReturnNotReady;
            __atomic_store_n(&armed224,1u,__ATOMIC_RELEASE);
            auto rc=armcpu_spi_mask(165,false);
            if(rc)__atomic_store_n(&armed224,0u,__ATOMIC_RELEASE);
            else __atomic_fetch_or(&hw224,16u,__ATOMIC_RELEASE);
            return rc;
        }
        enabled=true;return kIOReturnSuccess;
    }
    IOReturn disableInterrupt(IOService *n,int s) override {
        if(s || !callback || owner!=n)return kIOReturnNoInterrupt;
        if(action224){finish224();return kIOReturnSuccess;}
        enabled=false;return kIOReturnSuccess;
    }
    IOReturn causeInterrupt(IOService *n,int s) override {
        if(s || !callback || owner!=n || !enabled)return kIOReturnNotReady;
        callback(owner,&calls224,n,0);return kIOReturnSuccess;
    }
private:
    IOService *owner=nullptr;
    IOInterruptHandler callback=nullptr;
    bool enabled=false;
};
static unsigned loop224;
extern "C" unsigned hes_loop224(){return loop224;}
static void receive224(OSObject *target,void *ref,IOService *nub,int source){
    if(target==nub && ref==&calls224 && !source)++calls224;
}
// Synchronous diagnostic only. ArmCpu keeps its hardware one-shot masked.
static void testLoop224(IOService *n){
    if(n->registerInterrupt(0,n,receive224,&calls224)!=kIOReturnSuccess)return;
    unsigned bits=1;
    if(n->causeInterrupt(0)!=kIOReturnSuccess && !calls224)bits|=2;
    if(n->enableInterrupt(0)==kIOReturnSuccess)bits|=4;
    if(n->causeInterrupt(0)==kIOReturnSuccess && calls224==1)bits|=8;
    if(n->disableInterrupt(0)==kIOReturnSuccess)bits|=16;
    if(n->causeInterrupt(0)!=kIOReturnSuccess && calls224==1)bits|=32;
    if(n->unregisterInterrupt(0)==kIOReturnSuccess)bits|=64;
    if(n->causeInterrupt(0)!=kIOReturnSuccess && calls224==1)bits|=128;
    loop224=bits|((calls224&7)<<8);
}
static void arm224(IOService *n){
    if(loop224!=0x1ff || (hes_start_result217()&0x1fff07)!=0x107)return;
    auto loop=n->getWorkLoop();
    if(!loop)return;
    hw224=1;
    creating224=true;
    auto src=IOInterruptEventSource::interruptEventSource(n,hwReceive224,n,0);
    creating224=false;
    if(!src)return;
    if(src!=source224){src->release();return;}
    hw224|=2;
    if(loop->addEventSource(src)!=kIOReturnSuccess){src->release();return;}
    hw224|=4;
    // ArmCpu holds the handler until shutdown. Keep the successful source and provider alive.
    if(armcpu_spi_share(165,interrupt224,nullptr)!=kIOReturnSuccess){
        loop->removeEventSource(src);src->release();return;
    }
    n->retain();
    __atomic_fetch_or(&hw224,8u,__ATOMIC_RELEASE);
    unsigned test=hes_gic_test223();
    __atomic_fetch_or(&hw224,test<<8,__ATOMIC_RELEASE);
    if(test&2)src->enable();
}
OSDefineMetaClassAndStructors(HesUsbIrq224,IOInterruptController)
static bool install224(IOService *nub){
    uint32_t id=165;
    auto ctl=OSTypeAlloc(HesUsbIrq224);
    auto name=OSSymbol::withCString("HES-DWC3-SPI165");
    auto spec=OSData::withBytes(&id,sizeof(id));
    auto names=OSArray::withCapacity(1);
    auto specs=OSArray::withCapacity(1);
    auto pe=IOService::getPlatform();
    bool ok=pe && ctl && name && spec && names && specs && ctl->init() &&
        names->setObject(name) && specs->setObject(spec) &&
        nub->setProperty("IOInterruptSpecifiers",specs) &&
        nub->setProperty("IOInterruptControllers",names) &&
        pe->registerInterruptController(const_cast<OSSymbol*>(name),ctl)==kIOReturnSuccess;
    if(specs)specs->release();
    if(names)names->release();
    if(spec)spec->release();
    if(name)name->release();
    if(ctl)ctl->release();
    return ok;
}
class QcomDwc3Nub : public IOService {
    OSDeclareDefaultStructors(QcomDwc3Nub)
public:
    unsigned checkCore(){
        auto range=getDeviceMemoryWithIndex(0);
        if(!range)return 1;
        if(range->getPhysicalAddress()!=0x0a60c000)return 2;
        if(range->getLength()!=4096)return 7;
        IOMemoryMap *map=mapDeviceMemoryWithIndex(0,kIOMapInhibitCache);
        if(!map)return 3;
        const auto regs=reinterpret_cast<volatile const uint32_t *>(map->getVirtualAddress());
        unsigned rc=!regs?4:map->getLength()<0x124?5:regs[72]!=0x33313130u?6:0;
        map->release();
        return rc;
    }
};
OSDefineMetaClassAndStructors(QcomDwc3Nub,IOService)

extern "C" unsigned hes_publish_dwc3(unsigned *detail, volatile uint32_t *(*direct)()){
    IOService *parent=IOService::getPlatform();
    if(!parent)return 1;
    auto nub=OSTypeAlloc(QcomDwc3Nub);
    if(!nub)return 2;
    unsigned stage=3;
    if(nub->init()){
        stage=4;
        IODeviceMemory *window=IODeviceMemory::withRange(0x0a60c000,0x1000);
        OSArray *ranges=OSArray::withCapacity(1);
        unsigned char bus=0;
        if(window && ranges && ranges->setObject(window) &&
           nub->setProperty("bus-number",&bus,1) &&
           nub->setProperty("u1-init-disable",true) &&
           nub->setProperty("u2-init-disable",true) && install224(nub)){
            nub->setDeviceMemory(ranges);
            nub->setName("usb-drd0");
            stage=5;
            if(nub->attach(parent)){
                stage=6;
                unsigned rc=nub->checkCore();
                *detail=rc;
                // Independently verify the fixed HES window. Never publish a bad resource.
                auto regs=direct();
                unsigned alt=!regs?1:regs[72]!=0x33313130u?2:3;
                *detail|=alt<<3;
                if(alt==3 && rc!=1 && rc!=2 && rc!=6 && rc!=7){
                    stage=7;
                    if(nub->start(parent)){
                        nub->registerService();
                        stage=rc==0?hes_attach_xdci(nub):8;
                        if(stage==15){testLoop224(nub);arm224(nub);}
                    }
                }
                if(stage<8)nub->detach(parent);
            }
        }
        if(ranges)ranges->release();
        if(window)window->release();
    }
    nub->release();
    return stage;
}
