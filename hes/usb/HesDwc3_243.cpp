// SPDX-License-Identifier: BSD-2-Clause-Patent
// HES-W00 device-side provider. One level IRQ on the verified SPI 165 route.
#include <IOKit/IOService.h>
#include <IOKit/IOPlatformExpert.h>
#include <IOKit/IODeviceMemory.h>
#include <IOKit/IOMemoryDescriptor.h>
#include <libkern/c++/OSArray.h>
#include <libkern/c++/OSData.h>

extern "C" unsigned hes_attach_xdci(IOService *);
extern "C" void hes_irq_live243(unsigned);
extern "C" void hes_checkpoint243(unsigned);
extern "C" void hes_live243(unsigned,unsigned);
extern "C" unsigned hes_event_bits243();
#include <IOKit/IOInterruptController.h>
#include <IOKit/IOLib.h>
extern "C" IOReturn armcpu_spi_share(uint32_t,void(*)(void*),void*);
extern "C" IOReturn armcpu_spi_mask(uint32_t,bool);
extern "C" void hes_event_target243(void *);
extern "C" unsigned hes_native225();
static unsigned irqFlags243, busy243, armed243, readers243;
static unsigned pmNow243, pmPair243;
// First nonzero request: level[2:0], result class[4:3], IRQ events[6:5],
// subsequent nonzero/zero calls[8:7], overlap[9], reversed order[10], repeat[11].
static unsigned firstPower243;
extern "C" unsigned hes_first_power243(){
    return __atomic_load_n(&firstPower243,__ATOMIC_ACQUIRE);
}
extern "C" bool hes_power_begin243(unsigned long level){
    unsigned old=hes_first_power243();
    for(;;){
        if(!old && !level)return false;
        unsigned next=old ? old|(level?128u:256u)|((old&24)?0u:512u)
                          : (level>7?7u:unsigned(level));
        if(__atomic_compare_exchange_n(&firstPower243,&old,next,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))
            return old==0;
    }
}
extern "C" void hes_power_end243(int result){
    unsigned kind=result==0?1u:(result>0?2u:3u);
    __atomic_fetch_or(&firstPower243,kind<<3,__ATOMIC_RELEASE);
}
static void powerEvent243(unsigned shift){
    unsigned old=hes_first_power243();
    while(old && !(old&24)){
        unsigned bit=shift?64u:32u;
        unsigned next=old|bit;
        if(old&bit)next|=2048;
        if(shift && !(old&32))next|=1024;
        if(__atomic_compare_exchange_n(&firstPower243,&old,next,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))break;
    }
}
extern "C" void hes_pm_update243(unsigned value){
    __atomic_store_n(&pmNow243,value,__ATOMIC_RELEASE);
}
extern "C" unsigned hes_pm_pair243(){
    return __atomic_load_n(&pmPair243,__ATOMIC_ACQUIRE);
}
static void capturePower243(unsigned shift){
    powerEvent243(shift);
    unsigned sample=__atomic_load_n(&pmNow243,__ATOMIC_ACQUIRE);
    unsigned old=hes_pm_pair243();
    while(!(old&(15u<<shift))){
        unsigned next=old|((sample?sample:15u)<<shift);
        if(__atomic_compare_exchange_n(&pmPair243,&old,next,false,__ATOMIC_RELEASE,__ATOMIC_RELAXED))break;
    }
}
static unsigned removal243, currentPhase243, firstRemoval243;
extern "C" void hes_phase243(unsigned phase){
    __atomic_store_n(&currentPhase243,phase,__ATOMIC_RELEASE);
}
extern "C" unsigned hes_first_removal243(){
    return __atomic_load_n(&firstRemoval243,__ATOMIC_ACQUIRE);
}
extern "C" unsigned hes_removal243(){
    return __atomic_load_n(&removal243,__ATOMIC_ACQUIRE);
}
static IOService *owner243;
static volatile const uint32_t *irqRegs243;
static void *target243,*ref243;
static IOInterruptHandler handler243;
static void flag243(unsigned bits){__atomic_fetch_or(&irqFlags243,bits,__ATOMIC_RELEASE);}
extern "C" unsigned hes_irq243(){return __atomic_load_n(&irqFlags243,__ATOMIC_ACQUIRE);}
// GEVNTSIZ0 and DALEPENA on the already verified DWC3 globals page.
static unsigned detailIrq243,base243;
extern "C" unsigned hes_detail243(){return __atomic_load_n(&detailIrq243,__ATOMIC_ACQUIRE);}
extern "C" unsigned hes_base243(){return __atomic_load_n(&base243,__ATOMIC_ACQUIRE);}
static unsigned state243(unsigned gctl,unsigned ctl,unsigned status,unsigned out,unsigned in){
    return 32u|((out>>10)&1)|(((in>>10)&1)<<1)|(((ctl>>30)&1)<<2)|
           (((gctl>>11)&1)<<3)|(((status>>22)&1)<<4);
}
static void baseline243(volatile const uint32_t *p){
    __atomic_store_n(&base243,state243(p[68],p[449],p[451],p[515],p[519]),__ATOMIC_RELEASE);
}
static unsigned snapshot243(unsigned shift){
    auto p=__atomic_load_n(&irqRegs243,__ATOMIC_ACQUIRE);
    if(!p)return 0;
    unsigned sz=p[0x408/4],size=sz&0xffffu;
    unsigned addr=p[0x400/4]|p[0x404/4];
    unsigned ep=p[0x720/4]&3u;
    unsigned ctl=p[449],events=p[450],status=p[451],cmd=p[515];
    unsigned pos=shift==12?6:12;
    unsigned sample=state243(p[68],ctl,status,cmd,p[519]);
    __atomic_store_n(&base243,(hes_base243()&((1u<<pos)-1))|(sample<<pos),__ATOMIC_RELEASE);
    unsigned v=!!addr|(((sz>>31)&1)<<1)|((!!events)<<2)|((ctl>>31)<<3)|
       (((ctl>>30)&1)<<4)|(((status>>22)&1)<<5)|(ep<<6)|(((cmd>>12)&15)<<8);
    if(shift==12)__atomic_store_n(&detailIrq243,v,__ATOMIC_RELEASE);
    else __atomic_fetch_or(&detailIrq243,v<<12,__ATOMIC_RELEASE);
    return 2048u|(((size?1u:0u)|(ep==3?2u:0u))<<shift);
}
// Only draw a given event once, including when the handler rearms the line.
static unsigned irqSeen243;
static void irqMark243(unsigned code){
    unsigned bit=1u<<code;
    if(!(__atomic_fetch_or(&irqSeen243,bit,__ATOMIC_RELAXED)&bit))hes_irq_live243(code);
}
static void dispatch243(void*){
    // The earlier HES one-shot masks this level before this shared callback.
    __atomic_add_fetch(&readers243,1u,__ATOMIC_SEQ_CST);
    bool later=hes_removal243()!=0;
    if(later)irqMark243(7);
    auto owner=__atomic_load_n(&owner243,__ATOMIC_SEQ_CST);
    if(owner && __atomic_exchange_n(&armed243,0u,__ATOMIC_SEQ_CST)){
        flag243(64);
        if(later)irqMark243(8);
        handler243(target243,ref243,owner,0);
        flag243(128);
        if(later)irqMark243(9);
    }
    __atomic_sub_fetch(&readers243,1u,__ATOMIC_SEQ_CST);
}
static bool owns243(IOService *n,int s){
    return n && !s && __atomic_load_n(&owner243,__ATOMIC_SEQ_CST)==n;
}
extern "C" void hes_mark225(unsigned);
class HesUsbIrq243 : public IOInterruptController {
    OSDeclareDefaultStructors(HesUsbIrq243)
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
        bool later=hes_removal243()!=0;
        if(later)irqMark243(1);
        hes_mark225(32);flag243(1);
        hes_checkpoint243(0x20);
        int type=0;
        if(!h || getInterruptType(n,s,&type)!=kIOReturnSuccess){flag243(2);return kIOReturnBadArgument;}
        if(__atomic_exchange_n(&busy243,1u,__ATOMIC_ACQ_REL)){flag243(4);return kIOReturnBusy;}
        auto rc=armcpu_spi_mask(165,true);
        if(!rc)rc=armcpu_spi_share(165,dispatch243,nullptr);
        if(rc){flag243(8);__atomic_store_n(&busy243,0u,__ATOMIC_RELEASE);return rc;}
        hes_event_target243(t);
        target243=t;ref243=r;handler243=h;
        __atomic_store_n(&owner243,n,__ATOMIC_RELEASE);
        capturePower243(0);
        unsigned snapshot=snapshot243(12);
        flag243(16|snapshot);
        if(later){
            if(snapshot&2048)hes_live243(12,(hes_detail243()&0xfff)|(snapshot&0x3000));
            irqMark243(2);
        }
        hes_checkpoint243(0x21);
        return kIOReturnSuccess;
    }
    IOReturn unregisterInterrupt(IOService *n,int s) override {
        if(s || !n || !__atomic_compare_exchange_n(&owner243,&n,(IOService*)nullptr,false,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST))return kIOReturnNoInterrupt;
        __atomic_store_n(&armed243,0u,__ATOMIC_SEQ_CST);
        capturePower243(4);
        // Sample before drawing. The fields are independent atomic reads, not a
        // transactional snapshot. Only the first removal owns these live cells.
        unsigned phase=__atomic_load_n(&currentPhase243,__ATOMIC_ACQUIRE);
        bool first=!hes_removal243();
        if(!first)irqMark243(11);
        unsigned a=0,b=0,events=0;
        if(first){
            a=((phase&15)<<12)|((hes_pm_pair243()&255)<<4)|((hes_irq243()>>5)&15);
            events=hes_event_bits243();
            b=((events&31)<<11)|(hes_first_power243()&0x7ff);
        }
        hes_checkpoint243(0x22);
        if(first){
            hes_live243(6,a);
            hes_live243(7,b);
        }
        unsigned empty=0;
        if(phase)__atomic_compare_exchange_n(&firstRemoval243,&empty,phase,false,__ATOMIC_RELEASE,__ATOMIC_RELAXED);
        // Bit 1 marks completion of the wrapper's post-start snapshot.
        __atomic_fetch_or(&removal243,(hes_native225()&2)?2u:1u,__ATOMIC_RELEASE);
        flag243(snapshot243(14));
        auto rc=armcpu_spi_mask(165,true);
        while(__atomic_load_n(&readers243,__ATOMIC_SEQ_CST))IODelay(1);
        hes_checkpoint243(0x26);
        __atomic_store_n(&armed243,0u,__ATOMIC_SEQ_CST);
        if(armcpu_spi_mask(165,true))flag243(1024);
        target243=ref243=nullptr;handler243=nullptr;
        flag243(512|(rc?1024:0));
        hes_checkpoint243(0x23);
        __atomic_store_n(&busy243,0u,__ATOMIC_RELEASE);
        return rc;
    }
    IOReturn enableInterrupt(IOService *n,int s) override {
        __atomic_add_fetch(&readers243,1u,__ATOMIC_SEQ_CST);
        bool later=hes_removal243()!=0;
        if(later)irqMark243(3);
        if(!owns243(n,s)){
            __atomic_sub_fetch(&readers243,1u,__ATOMIC_SEQ_CST);
            if(later)irqMark243(4);
            return kIOReturnNoInterrupt;
        }
        __atomic_store_n(&armed243,1u,__ATOMIC_SEQ_CST);
        auto rc=armcpu_spi_mask(165,false);
        if(rc)__atomic_store_n(&armed243,0u,__ATOMIC_SEQ_CST);
        flag243(rc?1024:32);
        __atomic_sub_fetch(&readers243,1u,__ATOMIC_SEQ_CST);
        if(later){
            static unsigned successes;
            if(rc)irqMark243(6);
            else irqMark243(__atomic_exchange_n(&successes,1u,__ATOMIC_RELAXED)?12:5);
        }
        return rc;
    }
    IOReturn disableInterrupt(IOService *n,int s) override {
        __atomic_add_fetch(&readers243,1u,__ATOMIC_SEQ_CST);
        if(!owns243(n,s)){__atomic_sub_fetch(&readers243,1u,__ATOMIC_SEQ_CST);return kIOReturnNoInterrupt;}
        __atomic_store_n(&armed243,0u,__ATOMIC_SEQ_CST);
        auto rc=armcpu_spi_mask(165,true);
        flag243(256|(rc?1024:0));
        __atomic_sub_fetch(&readers243,1u,__ATOMIC_SEQ_CST);
        if(!rc && hes_removal243())irqMark243(10);
        return rc;
    }
    IOReturn causeInterrupt(IOService*,int) override{return kIOReturnUnsupported;}
};
OSDefineMetaClassAndStructors(HesUsbIrq243,IOInterruptController)
static bool install243(IOService *nub){
    uint32_t id=165;
    auto ctl=OSTypeAlloc(HesUsbIrq243);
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
static unsigned firstMissing,lastMissing,sequence243,middle243;
extern "C" unsigned hes_middle243(){return __atomic_load_n(&middle243,__ATOMIC_ACQUIRE);}
extern "C" unsigned hes_sequence243(){return __atomic_load_n(&sequence243,__ATOMIC_ACQUIRE);}
extern "C" unsigned hes_missing243(bool last){
    return __atomic_load_n(last?&lastMissing:&firstMissing,__ATOMIC_ACQUIRE);
}
static void trace243(unsigned bits){
    if((hes_native225()&3)==1)hes_mark225(bits);
}
static OSObject *property243(const char *key,OSObject *value){
    if(!key || (hes_native225()&3)!=1)return value;
    hes_mark225(value?64:128);
    if(!value){
        unsigned h=2166136261u,zero=0;
        for(unsigned i=0;i<128 && key[i];++i)h=(h^static_cast<unsigned char>(key[i]))*16777619u;
        unsigned event=h==0x502bfaddu?1:h==0xf132f851u?2:3;
        if(event==3){
            unsigned empty=0;
            __atomic_compare_exchange_n(&middle243,&empty,h,false,__ATOMIC_RELEASE,__ATOMIC_RELAXED);
        }
        unsigned prev=hes_sequence243();
        while((prev&3)!=event && !__atomic_compare_exchange_n(&sequence243,&prev,((prev<<2)|event)&4095u,false,__ATOMIC_RELEASE,__ATOMIC_RELAXED)){}
        __atomic_compare_exchange_n(&firstMissing,&zero,h,false,__ATOMIC_RELEASE,__ATOMIC_RELAXED);
        __atomic_store_n(&lastMissing,h,__ATOMIC_RELEASE);
    }
    return value;
}
class QcomDwc3Nub : public IOService {
    OSDeclareDefaultStructors(QcomDwc3Nub)
public:
    using IOService::getProperty;
    OSObject *getProperty(const char *k) const override {return property243(k,IOService::getProperty(k));}
    OSObject *getProperty(const OSSymbol *k) const override {return property243(k?k->getCStringNoCopy():nullptr,IOService::getProperty(k));}
    OSObject *getProperty(const OSString *k) const override {return property243(k?k->getCStringNoCopy():nullptr,IOService::getProperty(k));}
    IOItemCount getDeviceMemoryCount() override {trace243(256);return IOService::getDeviceMemoryCount();}
    IODeviceMemory *getDeviceMemoryWithIndex(unsigned i) override {
        auto r=IOService::getDeviceMemoryWithIndex(i);trace243(512|(r?0:1024)|(i?2048:0));return r;
    }
    IOMemoryMap *mapDeviceMemoryWithIndex(unsigned i,IOOptionBits opt=0) override {
        auto r=IOService::mapDeviceMemoryWithIndex(i,opt);trace243(4096|(r?0:8192)|(i?2048:0));return r;
    }
    IOReturn getInterruptType(int i,int *t) override {trace243(16384);return IOService::getInterruptType(i,t);}
    IOWorkLoop *getWorkLoop() const override {trace243(32768);return IOService::getWorkLoop();}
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

// IOUSBDeviceController::prepareDefaults looks up this provider property
// as OSData and uses its bytes as a C string before the first match.
static bool configureProvider243(IOService *nub){
    char config[]="standardBringup";
    if(!nub->setProperty("configuration-string",config,sizeof(config)))return false;
    auto data=OSDynamicCast(OSData,nub->getProperty("configuration-string"));
    return data && data->getLength()==sizeof(config) && data->isEqualTo(config,sizeof(config));
}

extern "C" unsigned hes_publish_dwc3(unsigned *detail, volatile uint32_t *(*direct)()){
    IOService *parent=IOService::getPlatform();
    if(!parent)return 1;
    auto nub=OSTypeAlloc(QcomDwc3Nub);
    if(!nub)return 2;
    unsigned stage=3;
    if(nub->init()){
        hes_checkpoint243(2);
        stage=4;
        IODeviceMemory *window=IODeviceMemory::withRange(0x0a60c000,0x1000);
        OSArray *ranges=OSArray::withCapacity(1);
        unsigned char bus=0;
        if(window && ranges && ranges->setObject(window) &&
           nub->setProperty("bus-number",&bus,1) &&
           nub->setProperty("u1-init-disable",true) &&
           nub->setProperty("u2-init-disable",true) && configureProvider243(nub) && install243(nub)){
            nub->setDeviceMemory(ranges);
            nub->setName("usb-drd0");
            stage=5;
            if(nub->attach(parent)){
                stage=6;
                hes_checkpoint243(3);
                unsigned rc=nub->checkCore();
                *detail=rc;
                // Independently verify the fixed HES window. Never publish a bad resource.
                auto regs=direct();
                unsigned alt=!regs?1:regs[72]!=0x33313130u?2:3;
                *detail|=alt<<3;
                if(alt==3 && rc!=1 && rc!=2 && rc!=6 && rc!=7){
                    stage=7;
                    if(nub->start(parent)){
                        baseline243(regs);
                        __atomic_store_n(&irqRegs243,regs,__ATOMIC_RELEASE);
                        hes_checkpoint243(4);
                        nub->registerService();
                        hes_checkpoint243(5);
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
