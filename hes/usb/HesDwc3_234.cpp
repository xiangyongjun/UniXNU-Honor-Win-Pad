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
// Observe IRQ requests without installing a second handler during native entry.
extern "C" void hes_mark225(unsigned);
class HesUsbIrq234 : public IOInterruptController {
    OSDeclareDefaultStructors(HesUsbIrq234)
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
    IOReturn registerInterrupt(IOService*,int,void*,IOInterruptHandler,void*) override{hes_mark225(32);return kIOReturnUnsupported;}
    IOReturn unregisterInterrupt(IOService*,int) override{return kIOReturnUnsupported;}
    IOReturn enableInterrupt(IOService*,int) override{return kIOReturnUnsupported;}
    IOReturn disableInterrupt(IOService*,int) override{return kIOReturnUnsupported;}
    IOReturn causeInterrupt(IOService*,int) override{return kIOReturnUnsupported;}
};
OSDefineMetaClassAndStructors(HesUsbIrq234,IOInterruptController)
static bool install234(IOService *nub){
    uint32_t id=165;
    auto ctl=OSTypeAlloc(HesUsbIrq234);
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
extern "C" unsigned hes_native225();
static unsigned firstMissing,lastMissing,sequence234,middle234;
extern "C" unsigned hes_middle234(){return __atomic_load_n(&middle234,__ATOMIC_ACQUIRE);}
extern "C" unsigned hes_sequence234(){return __atomic_load_n(&sequence234,__ATOMIC_ACQUIRE);}
extern "C" unsigned hes_missing234(bool last){
    return __atomic_load_n(last?&lastMissing:&firstMissing,__ATOMIC_ACQUIRE);
}
static void trace234(unsigned bits){
    if((hes_native225()&3)==1)hes_mark225(bits);
}
static OSObject *property234(const char *key,OSObject *value){
    if(!key || (hes_native225()&3)!=1)return value;
    hes_mark225(value?64:128);
    if(!value){
        unsigned h=2166136261u,zero=0;
        for(unsigned i=0;i<128 && key[i];++i)h=(h^static_cast<unsigned char>(key[i]))*16777619u;
        unsigned event=h==0x502bfaddu?1:h==0xf132f851u?2:3;
        if(event==3){
            unsigned empty=0;
            __atomic_compare_exchange_n(&middle234,&empty,h,false,__ATOMIC_RELEASE,__ATOMIC_RELAXED);
        }
        unsigned prev=hes_sequence234();
        while((prev&3)!=event && !__atomic_compare_exchange_n(&sequence234,&prev,((prev<<2)|event)&4095u,false,__ATOMIC_RELEASE,__ATOMIC_RELAXED)){}
        __atomic_compare_exchange_n(&firstMissing,&zero,h,false,__ATOMIC_RELEASE,__ATOMIC_RELAXED);
        __atomic_store_n(&lastMissing,h,__ATOMIC_RELEASE);
    }
    return value;
}
class QcomDwc3Nub : public IOService {
    OSDeclareDefaultStructors(QcomDwc3Nub)
public:
    using IOService::getProperty;
    OSObject *getProperty(const char *k) const override {return property234(k,IOService::getProperty(k));}
    OSObject *getProperty(const OSSymbol *k) const override {return property234(k?k->getCStringNoCopy():nullptr,IOService::getProperty(k));}
    OSObject *getProperty(const OSString *k) const override {return property234(k?k->getCStringNoCopy():nullptr,IOService::getProperty(k));}
    IOItemCount getDeviceMemoryCount() override {trace234(256);return IOService::getDeviceMemoryCount();}
    IODeviceMemory *getDeviceMemoryWithIndex(unsigned i) override {
        auto r=IOService::getDeviceMemoryWithIndex(i);trace234(512|(r?0:1024)|(i?2048:0));return r;
    }
    IOMemoryMap *mapDeviceMemoryWithIndex(unsigned i,IOOptionBits opt=0) override {
        auto r=IOService::mapDeviceMemoryWithIndex(i,opt);trace234(4096|(r?0:8192)|(i?2048:0));return r;
    }
    IOReturn getInterruptType(int i,int *t) override {trace234(16384);return IOService::getInterruptType(i,t);}
    IOWorkLoop *getWorkLoop() const override {trace234(32768);return IOService::getWorkLoop();}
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
           nub->setProperty("u2-init-disable",true) && install234(nub)){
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
