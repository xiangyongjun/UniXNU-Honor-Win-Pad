// SPDX-License-Identifier: BSD-2-Clause-Patent
// HES-W00 device-side provider. One level IRQ on the verified SPI 165 route.
#include <IOKit/IOService.h>
#include <IOKit/IOPlatformExpert.h>
#include <IOKit/IODeviceMemory.h>
#include <IOKit/IOMemoryDescriptor.h>
#include <libkern/c++/OSArray.h>
#include <libkern/c++/OSData.h>

extern "C" unsigned hes_attach_xdci(IOService *);
#include <IOKit/IOInterruptController.h>
#include <IOKit/IOLib.h>
extern "C" IOReturn armcpu_spi_share(uint32_t,void(*)(void*),void*);
extern "C" IOReturn armcpu_spi_mask(uint32_t,bool);
static unsigned irqFlags241, busy241, armed241, readers241;
static IOService *owner241;
static volatile const uint32_t *irqRegs241;
static void *target241,*ref241;
static IOInterruptHandler handler241;
static void flag241(unsigned bits){__atomic_fetch_or(&irqFlags241,bits,__ATOMIC_RELEASE);}
extern "C" unsigned hes_irq241(){return __atomic_load_n(&irqFlags241,__ATOMIC_ACQUIRE);}
// GEVNTSIZ0 and DALEPENA on the already verified DWC3 globals page.
static unsigned detailIrq241;
extern "C" unsigned hes_detail241(){return __atomic_load_n(&detailIrq241,__ATOMIC_ACQUIRE);}
static unsigned snapshot241(unsigned shift){
    auto p=__atomic_load_n(&irqRegs241,__ATOMIC_ACQUIRE);
    if(!p)return 0;
    unsigned sz=p[0x408/4],size=sz&0xffffu;
    unsigned addr=p[0x400/4]|p[0x404/4];
    unsigned ep=p[0x720/4]&3u;
    unsigned ctl=p[449],events=p[450],status=p[451],cmd=p[515];
    unsigned v=!!addr|(((sz>>31)&1)<<1)|((!!events)<<2)|((ctl>>31)<<3)|
       (((ctl>>30)&1)<<4)|(((status>>22)&1)<<5)|(ep<<6)|(((cmd>>12)&15)<<8);
    if(shift==12)__atomic_store_n(&detailIrq241,v,__ATOMIC_RELEASE);
    else __atomic_fetch_or(&detailIrq241,v<<12,__ATOMIC_RELEASE);
    return 2048u|(((size?1u:0u)|(ep==3?2u:0u))<<shift);
}
static void dispatch241(void*){
    // The earlier HES one-shot masks this level before this shared callback.
    __atomic_add_fetch(&readers241,1u,__ATOMIC_SEQ_CST);
    auto owner=__atomic_load_n(&owner241,__ATOMIC_SEQ_CST);
    if(owner && __atomic_exchange_n(&armed241,0u,__ATOMIC_SEQ_CST)){
        flag241(64);
        handler241(target241,ref241,owner,0);
        flag241(128);
    }
    __atomic_sub_fetch(&readers241,1u,__ATOMIC_SEQ_CST);
}
static bool owns241(IOService *n,int s){
    return n && !s && __atomic_load_n(&owner241,__ATOMIC_SEQ_CST)==n;
}
extern "C" void hes_mark225(unsigned);
class HesUsbIrq241 : public IOInterruptController {
    OSDeclareDefaultStructors(HesUsbIrq241)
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
        hes_mark225(32);flag241(1);
        int type=0;
        if(!h || getInterruptType(n,s,&type)!=kIOReturnSuccess){flag241(2);return kIOReturnBadArgument;}
        if(__atomic_exchange_n(&busy241,1u,__ATOMIC_ACQ_REL)){flag241(4);return kIOReturnBusy;}
        auto rc=armcpu_spi_mask(165,true);
        if(!rc)rc=armcpu_spi_share(165,dispatch241,nullptr);
        if(rc){flag241(8);__atomic_store_n(&busy241,0u,__ATOMIC_RELEASE);return rc;}
        target241=t;ref241=r;handler241=h;
        __atomic_store_n(&owner241,n,__ATOMIC_RELEASE);
        flag241(16|snapshot241(12));return kIOReturnSuccess;
    }
    IOReturn unregisterInterrupt(IOService *n,int s) override {
        if(s || !n || !__atomic_compare_exchange_n(&owner241,&n,(IOService*)nullptr,false,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST))return kIOReturnNoInterrupt;
        __atomic_store_n(&armed241,0u,__ATOMIC_SEQ_CST);
        flag241(snapshot241(14));
        auto rc=armcpu_spi_mask(165,true);
        while(__atomic_load_n(&readers241,__ATOMIC_SEQ_CST))IODelay(1);
        __atomic_store_n(&armed241,0u,__ATOMIC_SEQ_CST);
        if(armcpu_spi_mask(165,true))flag241(1024);
        target241=ref241=nullptr;handler241=nullptr;
        flag241(512|(rc?1024:0));
        __atomic_store_n(&busy241,0u,__ATOMIC_RELEASE);
        return rc;
    }
    IOReturn enableInterrupt(IOService *n,int s) override {
        __atomic_add_fetch(&readers241,1u,__ATOMIC_SEQ_CST);
        if(!owns241(n,s)){__atomic_sub_fetch(&readers241,1u,__ATOMIC_SEQ_CST);return kIOReturnNoInterrupt;}
        __atomic_store_n(&armed241,1u,__ATOMIC_SEQ_CST);
        auto rc=armcpu_spi_mask(165,false);
        if(rc)__atomic_store_n(&armed241,0u,__ATOMIC_SEQ_CST);
        flag241(rc?1024:32);__atomic_sub_fetch(&readers241,1u,__ATOMIC_SEQ_CST);return rc;
    }
    IOReturn disableInterrupt(IOService *n,int s) override {
        __atomic_add_fetch(&readers241,1u,__ATOMIC_SEQ_CST);
        if(!owns241(n,s)){__atomic_sub_fetch(&readers241,1u,__ATOMIC_SEQ_CST);return kIOReturnNoInterrupt;}
        __atomic_store_n(&armed241,0u,__ATOMIC_SEQ_CST);
        auto rc=armcpu_spi_mask(165,true);
        flag241(256|(rc?1024:0));__atomic_sub_fetch(&readers241,1u,__ATOMIC_SEQ_CST);return rc;
    }
    IOReturn causeInterrupt(IOService*,int) override{return kIOReturnUnsupported;}
};
OSDefineMetaClassAndStructors(HesUsbIrq241,IOInterruptController)
static bool install241(IOService *nub){
    uint32_t id=165;
    auto ctl=OSTypeAlloc(HesUsbIrq241);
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
static unsigned firstMissing,lastMissing,sequence241,middle241;
extern "C" unsigned hes_middle241(){return __atomic_load_n(&middle241,__ATOMIC_ACQUIRE);}
extern "C" unsigned hes_sequence241(){return __atomic_load_n(&sequence241,__ATOMIC_ACQUIRE);}
extern "C" unsigned hes_missing241(bool last){
    return __atomic_load_n(last?&lastMissing:&firstMissing,__ATOMIC_ACQUIRE);
}
static void trace241(unsigned bits){
    if((hes_native225()&3)==1)hes_mark225(bits);
}
static OSObject *property241(const char *key,OSObject *value){
    if(!key || (hes_native225()&3)!=1)return value;
    hes_mark225(value?64:128);
    if(!value){
        unsigned h=2166136261u,zero=0;
        for(unsigned i=0;i<128 && key[i];++i)h=(h^static_cast<unsigned char>(key[i]))*16777619u;
        unsigned event=h==0x502bfaddu?1:h==0xf132f851u?2:3;
        if(event==3){
            unsigned empty=0;
            __atomic_compare_exchange_n(&middle241,&empty,h,false,__ATOMIC_RELEASE,__ATOMIC_RELAXED);
        }
        unsigned prev=hes_sequence241();
        while((prev&3)!=event && !__atomic_compare_exchange_n(&sequence241,&prev,((prev<<2)|event)&4095u,false,__ATOMIC_RELEASE,__ATOMIC_RELAXED)){}
        __atomic_compare_exchange_n(&firstMissing,&zero,h,false,__ATOMIC_RELEASE,__ATOMIC_RELAXED);
        __atomic_store_n(&lastMissing,h,__ATOMIC_RELEASE);
    }
    return value;
}
class QcomDwc3Nub : public IOService {
    OSDeclareDefaultStructors(QcomDwc3Nub)
public:
    using IOService::getProperty;
    OSObject *getProperty(const char *k) const override {return property241(k,IOService::getProperty(k));}
    OSObject *getProperty(const OSSymbol *k) const override {return property241(k?k->getCStringNoCopy():nullptr,IOService::getProperty(k));}
    OSObject *getProperty(const OSString *k) const override {return property241(k?k->getCStringNoCopy():nullptr,IOService::getProperty(k));}
    IOItemCount getDeviceMemoryCount() override {trace241(256);return IOService::getDeviceMemoryCount();}
    IODeviceMemory *getDeviceMemoryWithIndex(unsigned i) override {
        auto r=IOService::getDeviceMemoryWithIndex(i);trace241(512|(r?0:1024)|(i?2048:0));return r;
    }
    IOMemoryMap *mapDeviceMemoryWithIndex(unsigned i,IOOptionBits opt=0) override {
        auto r=IOService::mapDeviceMemoryWithIndex(i,opt);trace241(4096|(r?0:8192)|(i?2048:0));return r;
    }
    IOReturn getInterruptType(int i,int *t) override {trace241(16384);return IOService::getInterruptType(i,t);}
    IOWorkLoop *getWorkLoop() const override {trace241(32768);return IOService::getWorkLoop();}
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
           nub->setProperty("u2-init-disable",true) && install241(nub)){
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
                        __atomic_store_n(&irqRegs241,regs,__ATOMIC_RELEASE);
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
