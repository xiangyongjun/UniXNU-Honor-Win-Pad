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
// Only expose type discovery. The existing ArmCpu one-shot owns INTID 165.
static unsigned calls221;
class HesUsbIrq221 : public IOInterruptController {
    OSDeclareDefaultStructors(HesUsbIrq221)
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
        if(s || n!=t || !n || !h || r!=&calls221 || callback)return kIOReturnUnsupported;
        owner=n;callback=h;enabled=false;return kIOReturnSuccess;
    }
    IOReturn unregisterInterrupt(IOService *n,int s) override {
        if(s || !callback || owner!=n)return kIOReturnNoInterrupt;
        enabled=false;callback=nullptr;owner=nullptr;return kIOReturnSuccess;
    }
    IOReturn enableInterrupt(IOService *n,int s) override {
        if(s || !callback || owner!=n)return kIOReturnNoInterrupt;
        enabled=true;return kIOReturnSuccess;
    }
    IOReturn disableInterrupt(IOService *n,int s) override {
        if(s || !callback || owner!=n)return kIOReturnNoInterrupt;
        enabled=false;return kIOReturnSuccess;
    }
    IOReturn causeInterrupt(IOService *n,int s) override {
        if(s || !callback || owner!=n || !enabled)return kIOReturnNotReady;
        callback(owner,&calls221,n,0);return kIOReturnSuccess;
    }
private:
    IOService *owner=nullptr;
    IOInterruptHandler callback=nullptr;
    bool enabled=false;
};
static unsigned loop221;
extern "C" unsigned hes_loop221(){return loop221;}
static void receive221(OSObject *target,void *ref,IOService *nub,int source){
    if(target==nub && ref==&calls221 && !source)++calls221;
}
// Synchronous diagnostic only. ArmCpu keeps its hardware one-shot masked.
static void testLoop221(IOService *n){
    if(n->registerInterrupt(0,n,receive221,&calls221)!=kIOReturnSuccess)return;
    unsigned bits=1;
    if(n->causeInterrupt(0)!=kIOReturnSuccess && !calls221)bits|=2;
    if(n->enableInterrupt(0)==kIOReturnSuccess)bits|=4;
    if(n->causeInterrupt(0)==kIOReturnSuccess && calls221==1)bits|=8;
    if(n->disableInterrupt(0)==kIOReturnSuccess)bits|=16;
    if(n->causeInterrupt(0)!=kIOReturnSuccess && calls221==1)bits|=32;
    if(n->unregisterInterrupt(0)==kIOReturnSuccess)bits|=64;
    if(n->causeInterrupt(0)!=kIOReturnSuccess && calls221==1)bits|=128;
    loop221=bits|((calls221&7)<<8);
}
OSDefineMetaClassAndStructors(HesUsbIrq221,IOInterruptController)
static bool install221(IOService *nub){
    uint32_t id=165;
    auto ctl=OSTypeAlloc(HesUsbIrq221);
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
           nub->setProperty("u2-init-disable",true) && install221(nub)){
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
                        if(stage==15)testLoop221(nub);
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
