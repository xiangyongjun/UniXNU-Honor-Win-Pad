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
// Publish an immutable diagnostic callback for the lifetime of this boot.
extern "C" IOReturn armcpu_spi_share(uint32_t,void(*)(void*),void*);
extern "C" IOReturn armcpu_spi_mask(uint32_t,bool);
extern "C" unsigned hes_start_result217();
static unsigned hw222,armed222;
static IOInterruptHandler action222;
static IOService *target222;
static void interrupt222(void*){
    if(!__atomic_exchange_n(&armed222,0u,__ATOMIC_ACQ_REL))return;
    __atomic_fetch_or(&hw222,32u,__ATOMIC_RELAXED);
    action222(target222,&hw222,target222,0);
}
static void hwReceive222(OSObject *t,void *r,IOService *n,int s){
    if(t==n && r==&hw222 && !s)__atomic_fetch_or(&hw222,64u,__ATOMIC_RELEASE);
}
extern "C" unsigned finish222(){
    unsigned bits=__atomic_load_n(&hw222,__ATOMIC_ACQUIRE);
    if(bits&8){
        __atomic_store_n(&armed222,0u,__ATOMIC_RELEASE);
        if(armcpu_spi_mask(165,true)==kIOReturnSuccess)__atomic_fetch_or(&hw222,128u,__ATOMIC_RELAXED);
    }
    return __atomic_load_n(&hw222,__ATOMIC_ACQUIRE);
}
static unsigned calls222;
class HesUsbIrq222 : public IOInterruptController {
    OSDeclareDefaultStructors(HesUsbIrq222)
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
        if(n && n==t && !s && h && r==&hw222 && !callback && !action222){
            n->retain();target222=n;action222=h;owner=n;callback=h;
            return kIOReturnSuccess;
        }
        if(s || n!=t || !n || !h || r!=&calls222 || callback)return kIOReturnUnsupported;
        owner=n;callback=h;enabled=false;return kIOReturnSuccess;
    }
    IOReturn unregisterInterrupt(IOService *n,int s) override {
        if(s || !callback || owner!=n)return kIOReturnNoInterrupt;
        if(action222)return kIOReturnUnsupported;
        enabled=false;callback=nullptr;owner=nullptr;return kIOReturnSuccess;
    }
    IOReturn enableInterrupt(IOService *n,int s) override {
        if(s || !callback || owner!=n)return kIOReturnNoInterrupt;
        if(action222){
            __atomic_store_n(&armed222,1u,__ATOMIC_RELEASE);
            auto rc=armcpu_spi_mask(165,false);
            if(rc)__atomic_store_n(&armed222,0u,__ATOMIC_RELEASE);
            return rc;
        }
        enabled=true;return kIOReturnSuccess;
    }
    IOReturn disableInterrupt(IOService *n,int s) override {
        if(s || !callback || owner!=n)return kIOReturnNoInterrupt;
        if(action222){finish222();return kIOReturnSuccess;}
        enabled=false;return kIOReturnSuccess;
    }
    IOReturn causeInterrupt(IOService *n,int s) override {
        if(s || !callback || owner!=n || !enabled)return kIOReturnNotReady;
        callback(owner,&calls222,n,0);return kIOReturnSuccess;
    }
private:
    IOService *owner=nullptr;
    IOInterruptHandler callback=nullptr;
    bool enabled=false;
};
static unsigned loop222;
extern "C" unsigned hes_loop222(){return loop222;}
static void receive222(OSObject *target,void *ref,IOService *nub,int source){
    if(target==nub && ref==&calls222 && !source)++calls222;
}
// Synchronous diagnostic only. ArmCpu keeps its hardware one-shot masked.
static void testLoop222(IOService *n){
    if(n->registerInterrupt(0,n,receive222,&calls222)!=kIOReturnSuccess)return;
    unsigned bits=1;
    if(n->causeInterrupt(0)!=kIOReturnSuccess && !calls222)bits|=2;
    if(n->enableInterrupt(0)==kIOReturnSuccess)bits|=4;
    if(n->causeInterrupt(0)==kIOReturnSuccess && calls222==1)bits|=8;
    if(n->disableInterrupt(0)==kIOReturnSuccess)bits|=16;
    if(n->causeInterrupt(0)!=kIOReturnSuccess && calls222==1)bits|=32;
    if(n->unregisterInterrupt(0)==kIOReturnSuccess)bits|=64;
    if(n->causeInterrupt(0)!=kIOReturnSuccess && calls222==1)bits|=128;
    loop222=bits|((calls222&7)<<8);
}
static void arm222(IOService *n){
    if(loop222!=0x1ff || (hes_start_result217()&0x1fff07)!=0x107)return;
    hw222=1;
    if(n->registerInterrupt(0,n,hwReceive222,&hw222)!=kIOReturnSuccess)return;
    hw222|=2;
    if(armcpu_spi_share(165,interrupt222,nullptr)!=kIOReturnSuccess)return;
    __atomic_fetch_or(&hw222,12u,__ATOMIC_RELEASE);
    if(n->enableInterrupt(0)==kIOReturnSuccess)__atomic_fetch_or(&hw222,16u,__ATOMIC_RELEASE);
}
OSDefineMetaClassAndStructors(HesUsbIrq222,IOInterruptController)
static bool install222(IOService *nub){
    uint32_t id=165;
    auto ctl=OSTypeAlloc(HesUsbIrq222);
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
           nub->setProperty("u2-init-disable",true) && install222(nub)){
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
                        if(stage==15){testLoop222(nub);arm222(nub);}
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
