// SPDX-License-Identifier: BSD-2-Clause-Patent
#include "OriginalUsbXdciABI.h"
#include <IOKit/IOMemoryDescriptor.h>
#include <mach/kmod.h>
#ifdef HES_PHASE243
extern "C" void hes_phase243(unsigned);
extern "C" void hes_checkpoint243(unsigned);
extern "C" void hes_live243(unsigned,unsigned);
extern "C" void hes_progress243(unsigned,bool);
extern "C" unsigned hes_ep_route243(unsigned,unsigned);
extern "C" void hes_cell243(unsigned,unsigned);
static unsigned pollTrace243;
extern "C" unsigned hes_poll243(){return __atomic_load_n(&pollTrace243,__ATOMIC_ACQUIRE);}
extern "C" unsigned hes_irq243();
extern "C" void hes_pm_update243(unsigned);
extern "C" bool hes_power_begin243(unsigned long);
extern "C" void hes_power_end243(int);
#define HES_RECORD_PM243(x) hes_pm_update243(x)
#define HES_BEGIN_PM243(x) bool firstPower=hes_power_begin243(x)
#define HES_END_PM243(x) do { if(firstPower)hes_power_end243(x); } while(0)
#else
#define HES_RECORD_PM243(x) ((void)0)
#define HES_BEGIN_PM243(x) ((void)0)
#define HES_END_PM243(x) ((void)0)
#endif
#ifdef HES_XDCI217
#include "prepare216.h"
static unsigned result217;
#ifdef HES_NATIVE225
#ifdef HES_PARAM228
unsigned param228;
extern "C" unsigned hes_params228(){return __atomic_load_n(&param228,__ATOMIC_ACQUIRE);}
#endif
static unsigned native225;
extern "C" void hes_mark225(unsigned bits){__atomic_fetch_or(&native225,bits,__ATOMIC_RELEASE);}
extern "C" unsigned hes_native225(){return __atomic_load_n(&native225,__ATOMIC_ACQUIRE);}
#endif
extern "C" unsigned hes_start_result217(){return result217;}
#endif
extern kmod_info_t g_kernel_kmod_info;
extern "C" void hes_xdci_init(void) __asm__("__GLOBAL__sub_I_HesXdci.cpp");

static inline void hook227(unsigned bit){
#ifdef HES_TRACE227
#ifdef HES_CLIENT233
    if(bit==17 && (hes_native225()&1)){hes_mark225(1u<<bit);return;}
#endif
    if((hes_native225()&3)==1)hes_mark225(1u<<bit);
#else
    (void)bit;
#endif
}
#ifdef HES_TRANSPORT236
static unsigned trace236;
extern "C" unsigned hes_transport236(){return __atomic_load_n(&trace236,__ATOMIC_ACQUIRE);}
static void mark236(unsigned mask){__atomic_fetch_or(&trace236,mask,__ATOMIC_RELEASE);}
static bool running236(volatile const uint32_t *regs){
    mark236(1);
    if(!regs || regs[72]!=0x33313130u)return false;
    unsigned ctl=regs[449],status=regs[451];
    if(ctl==~0u || status==~0u)return false;
    bool run=ctl>>31,halted=status&(1u<<22);
    bool active=run && !halted && !(ctl&(1u<<30));
    mark236(2u|(run?4u:0u)|(halted?8u:0u)|(active?16u:0u));
    return active;
}
static void inspect236(IOService *service,unsigned depth){
    auto it=service->getClientIterator();
    if(!it){mark236(2048);return;}
    while(auto obj=it->getNextObject()){
        auto c=OSDynamicCast(IOService,obj);
        if(!c || (c->getState()&kIOServiceInactiveState))continue;
        if(c->metaCast("IOUSBDeviceConfigurator"))mark236(32);
        if(c->metaCast("IOUSBDeviceInterface"))mark236(64);
        if(c->metaCast("AppleUSBDeviceMux"))mark236(128);
        if(c->getProperty("USBDeviceFunction"))mark236(256);
        if(depth)mark236(512);
        if(depth<2)inspect236(c,depth+1);
    }
    mark236(it->isValid()?1024:2048);
    it->release();
}
#endif
#ifdef HES_PM237
static unsigned pm237;
extern "C" unsigned hes_transport237(){return __atomic_load_n(&pm237,__ATOMIC_ACQUIRE);}
static void pmMark237(unsigned bits){__atomic_fetch_or(&pm237,bits,__ATOMIC_RELEASE);}
static void sample237(IOService *child,IOService *parent){
    unsigned flags=2048;
    if(gIOPowerPlane){
        flags|=1;
        if(parent->inPlane(gIOPowerPlane))flags|=2;
        if(child->inPlane(gIOPowerPlane)){
            flags|=4;
            auto level=child->getPowerState();
            flags|=(level>6?7u:unsigned(level))<<8;
        }
    }
    pmMark237(flags);
}
#endif
#ifdef HES_PHASE243
#include "reset_time243.h"
#include "stock243.h"
static unsigned resetTrace243;
static hesusb::ResetTime243 resetTime243;
static inline uint64_t counter243(){
    uint64_t ticks;
    __asm__ volatile("isb\n\tmrs %0, cntvct_el0" : "=r"(ticks) :: "memory");
    return ticks;
}
static hesusb::Stock243 stock243{};
static unsigned ssPhoto243;
extern "C" unsigned hes_ss_arm243(const hesusb::Stock243 *board,unsigned repeater){
    // Copy permanent mappings and captureless callbacks, never the caller's stack.
    stock243=*board;
    if(!stock243.start(repeater))return stock243.fault;
    unsigned before=stock243.sample(false);
    if(!stock243.idle() || (before&0xbff)!=0xbff)
        return 0xc01e9000u|before;
    __atomic_store_n(&ssPhoto243,0xbf000000u|(before<<12),__ATOMIC_RELEASE);
    return 0;
}
extern "C" unsigned hes_reset_photo243(){
    unsigned photo=__atomic_load_n(&ssPhoto243,__ATOMIC_ACQUIRE);
    if(!photo)return resetTime243.photo();
    if((photo>>24)==0xbf && resetTime243.photo()==hesusb::ResetTime243::multiple)
        return (photo&0xfffff000u)|hesusb::Ss243::repeated;
    return photo;
}
extern "C" unsigned hes_reset_trace243(){
    return __atomic_load_n(&resetTrace243,__ATOMIC_ACQUIRE);
}
#endif
class QcomDwc3Xdci : public AppleUSBXDCI {
    OSDeclareDefaultStructors(QcomDwc3Xdci)
public:
#ifdef HES_PM237
    unsigned long initialPowerStateForDomainState(IOPMPowerFlags f) override {
        pmMark237(8);
        return AppleUSBXDCI::initialPowerStateForDomainState(f);
    }
    IOReturn setPowerState(unsigned long level,IOService *device) override {
        pmMark237(16|(level?32:0));
        HES_RECORD_PM243(level?2:1);
        HES_BEGIN_PM243(level);
#ifdef HES_PHASE243
        if(firstPower)hes_checkpoint243(0x19);
#endif
        auto result=AppleUSBXDCI::setPowerState(level,device);
        HES_END_PM243(result);
#ifdef HES_PHASE243
        if(firstPower)hes_checkpoint243(0x1a);
#endif
        HES_RECORD_PM243((level?4:3)+(result!=0?2:0));
        return result;
    }
    IOReturn powerStateWillChangeTo(IOPMPowerFlags f,unsigned long level,IOService *device) override {
        pmMark237(64);
        HES_RECORD_PM243(level?8:7);
        return AppleUSBXDCI::powerStateWillChangeTo(f,level,device);
    }
    IOReturn powerStateDidChangeTo(IOPMPowerFlags f,unsigned long level,IOService *device) override {
        pmMark237(128);
#ifdef HES_PHASE243
        static unsigned observed;
        bool first=level && !__atomic_exchange_n(&observed,1u,__ATOMIC_RELAXED);
        if(level)hes_checkpoint243(0x25);
        if(first)hes_live243(13,device==this?1:2);
#endif
        HES_RECORD_PM243(level?10:9);
        auto result=AppleUSBXDCI::powerStateDidChangeTo(f,level,device);
#ifdef HES_PHASE243
        if(first)hes_live243(14,result?2:1);
#endif
        return result;
    }
#endif
#ifdef HES_TRACE227
    IOWorkLoop *getWorkLoop() const override {
        hook227(22);
        auto loop=AppleUSBXDCI::getWorkLoop();
        hook227(loop?23:24);
        return loop;
    }
#endif
#ifdef HES_PHASE243
    // Keep observation state outside the ABI-sized controller object.
    static unsigned &epWindow243(){static unsigned window;return window;}
    // One sample per boot. The MMIO wrappers only store observations.
    unsigned epContext243(){
        if(isInactive() || !stock243.powered())return 0;
        auto d=stock243.d;
        unsigned phy=d[128],ctl=d[449],status=d[451],eps=d[456];
        if(phy==~0u || ctl==~0u || status==~0u || eps==~0u)return 0;
        return 0x8000u|((phy>>6)&1)|((ctl>>31)<<1)|(((status>>22)&1)<<2)|
               ((eps&3)<<3)|(((ctl>>30)&1)<<5)|((phy>>31)<<6);
    }
    // DE: four 6-bit slots with valid, CMDACT and status. Do not infer
    // the status-read site from the ordinal when several busy reads occur.
    static void recordRead243(unsigned value){
        unsigned v=__atomic_load_n(&pollTrace243,__ATOMIC_RELAXED);
        if(!(v&(1u<<25)) || (v&(1u<<26)))return;
        for(unsigned n=0;n<24;n+=6){
            if(v&(32u<<n))continue;
            unsigned cell=32u|((value>>6)&16)|((value>>12)&15);
            // A concurrent reader must claim its own slot, never merge status bits.
            if(__atomic_compare_exchange_n(&pollTrace243,&v,v|(cell<<n),false,
                                           __ATOMIC_ACQ_REL,__ATOMIC_RELAXED)){
                hes_cell243(n/6,cell);
                return;
            }
            if(v&(1u<<26))return;
        }
    }
    static unsigned *epSamples243(){static unsigned samples[4];return samples;}
    static void epSample243(unsigned index,unsigned value){
        __atomic_store_n(epSamples243()+index,0x10000u|(value&0xffffu),__ATOMIC_RELEASE);
    }
    IOReturn sendEndpointCommand(int ep,unsigned op,unsigned short param,bool wait,bool ioc,
                                  unsigned hi,unsigned lo,unsigned extra) override {
        // One controller per boot. Never retry a known rejected stream or
        // race the first route sample. A route alone does not grant a DMA lease.
        static unsigned blocked;
        if(op==6 && __atomic_exchange_n(&blocked,1u,__ATOMIC_ACQ_REL))return kIOReturnNotReady;
        const bool watch=ep==0 && op==6 && epAdvance243(1,2);
        if(op==6 && !watch)__atomic_store_n(&blocked,0u,__ATOMIC_RELEASE);
        if(ep==0 && !watch)epAdvance243(9,3); // never attribute a retry to the first request
        if(watch){
            unsigned route=hes_ep_route243(hi,lo);
            if(route!=8 && route!=9){
                epAdvance243(2,3);
                hes_live243(5,0xe200u|route);
                return kIOReturnNotReady;
            }
            __atomic_store_n(&blocked,0u,__ATOMIC_RELEASE);
            const unsigned context=epContext243();
            // Native XDCI rejects wait && ioc before accessing DEPCMD.
            // Preserve both caller flags, including on retries.
            hes_live243(10,context);
        }
        if(watch)
            hes_live243(3,0x8000u|(wait?1u:0u)|(ioc?2u:0u)|((hi||lo)?4u:0u)|
                              ((lo&15)?8u:0u)|(param?16u:0u)|(extra?32u:0u));
        // EFI UsbfnDwc3Dxe 0x99ec: order prepared SETUP data before parameter MMIO.
        if(watch)__asm__ volatile("dmb sy" ::: "memory");
        auto rc=AppleUSBXDCI::sendEndpointCommand(ep,op,param,wait,ioc,hi,lo,extra);
        if(watch){
            // DD: keep MMIO callbacks free of display work. Observe the
            // caller's existing DEPCMD read only on native success.
            unsigned phase=__atomic_exchange_n(&epWindow243(),rc?3u:9u,__ATOMIC_ACQ_REL);
            __atomic_fetch_or(&pollTrace243,(1u<<26)|(rc?1u<<27:0u),__ATOMIC_RELEASE);
            hes_live243(5,rc?0x8000u|((unsigned)rc&0x7fff):0);
            unsigned pre=__atomic_load_n(epSamples243(),__ATOMIC_ACQUIRE);
            unsigned write=__atomic_load_n(epSamples243()+1,__ATOMIC_ACQUIRE);
            unsigned poll=__atomic_load_n(epSamples243()+2,__ATOMIC_ACQUIRE);
            if(pre)hes_live243(8,pre&0xffffu);
            if(write)hes_live243(4,write&0xffffu);
            if(poll)hes_live243(11,poll&0xffffu);
            if(pre)hes_progress243(0,pre&0x400);
            if(write)hes_progress243(1,false);
            if(poll)hes_progress243(2,poll&0x400);
            if(phase==7)hes_progress243(3,false);
        }
        return rc;
    }
    static bool epAdvance243(unsigned expected,unsigned next){
        return __atomic_compare_exchange_n(&epWindow243(),&expected,next,false,
                                           __ATOMIC_ACQ_REL,__ATOMIC_RELAXED);
    }
    unsigned readReg(unsigned reg) override {
        unsigned value=AppleUSBXDCI::readReg(reg);
        if(reg==0x80c){
            if(epAdvance243(2,4)){
                epSample243(0,value);
                __atomic_fetch_or(&pollTrace243,1u<<24,__ATOMIC_RELEASE);
            }else if(epAdvance243(5,6)){
                epSample243(2,value);
            }else if(epAdvance243(9,10)){
                epSample243(3,(value>>16)&0x7f);
            }
            recordRead243(value);
            if(!(value&0x400))epAdvance243(6,7);
        }
        return value;
    }
    void writeReg(unsigned reg,unsigned value) override {
        bool watched=reg==0x80c && (value&15)==6 && epAdvance243(4,8);
        // EFI 0x9154: order parameter writes before the EP0 doorbell.
        if(watched)__asm__ volatile("dmb sy" ::: "memory");
        AppleUSBXDCI::writeReg(reg,value);
        if(watched){
            epSample243(1,value);
            __atomic_fetch_or(&pollTrace243,1u<<25,__ATOMIC_RELEASE);
            epAdvance243(8,5);
        }
    }
    void opaque353_264454() override {
        static unsigned entered;
        bool first=!__atomic_exchange_n(&entered,1u,__ATOMIC_RELAXED);
        if(first)__atomic_store_n(&epWindow243(),1u,__ATOMIC_RELEASE);
        AppleUSBXDCI::opaque353_264454();
        if(first){
            epAdvance243(1,0);
            epAdvance243(9,3);
            unsigned resource=__atomic_load_n(epSamples243()+3,__ATOMIC_ACQUIRE);
            hes_live243(9,resource?0xd680u|(resource&0x7fu):0xd605u);
        }
    }
    IOReturn XDCI_CONTROLLER_RESET() override {
        __atomic_fetch_or(&resetTrace243,1u,__ATOMIC_RELEASE);
        bool first=resetTime243.begin();
        hes_checkpoint243(8);
        uint64_t hz;
        __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(hz));
        uint64_t start=counter243();
        IOReturn result=AppleUSBXDCI::XDCI_CONTROLLER_RESET();
        uint64_t end=counter243();
        hes_checkpoint243(9);
        hes_checkpoint243(result==kIOReturnTimeout?10:result==kIOReturnSuccess?11:13);
        unsigned flags=result?2u:4u;
        // The native driver owns CSFTRST. Never retry it or treat a late
        // completion as success. Only this callback can run the Usbfn tail.
        if(first && !isInactive() && __atomic_load_n(&ssPhoto243,__ATOMIC_ACQUIRE)){
            if(result==kIOReturnTimeout){
                if(stock243.powered()){
                    unsigned ctl=stock243.d[449];
                    flags|=ctl==~0u?8u:(ctl&(1u<<30))?16u:32u;
                }else flags|=8;
                __atomic_fetch_or(&ssPhoto243,stock243.sample(false),__ATOMIC_RELEASE);
            }else if(result==kIOReturnSuccess){
                if(!stock243.finishReset()){
                    __atomic_store_n(&ssPhoto243,stock243.fault|0x01000000u,__ATOMIC_RELEASE);
                    hes_checkpoint243(13);
                    result=kIOReturnIOError;
                }else{
                    hes_checkpoint243(12);
                    unsigned post=stock243.sample(true);
                    __atomic_fetch_or(&ssPhoto243,post,__ATOMIC_RELEASE);
                    hes_live243(2,post);
                }
            }
        }
        __atomic_fetch_or(&resetTrace243,flags,__ATOMIC_RELEASE);
        if(first){
            resetTime243.finish(start,end,unsigned(hz));
            hes_checkpoint243(0x1f);
        }
        return result;
    }
#endif
    bool XDCI_KEEP_CONFIGURATIONS() override {hook227(16);return false;}
    bool XDCI_TRANSPORT_ACTIVE() override {
        hook227(17);
#ifdef HES_TRANSPORT236
        uintptr_t va=0;
        if((hes_native225()&7)==7 && !isInactive())
            __builtin_memcpy(&va,reinterpret_cast<const unsigned char*>(this)+0x450,sizeof(va));
        return running236(reinterpret_cast<volatile const uint32_t*>(va));
#else
        return false;
#endif
    }
#ifdef HES_XDCI218
    // Only accept an already powered, halted controller. Never switch rails.
    IOReturn XDCI_POWER_ON() override {
#ifdef HES_NATIVE225
        if(hes_native225()&1)hes_mark225(8);
#endif
        auto p=getProvider();
        auto m=p?p->mapDeviceMemoryWithIndex(0,kIOMapInhibitCache):nullptr;
        if(!m)return kIOReturnNotReady;
        bool ready=m->getLength()>=457*sizeof(uint32_t) &&
            hes216::powered(reinterpret_cast<volatile const uint32_t *>(m->getVirtualAddress()));
        m->release();
#ifdef HES_NATIVE225
        if(ready && (hes_native225()&1))hes_mark225(16);
#endif
        return ready?kIOReturnSuccess:kIOReturnNotReady;
    }
#else
    IOReturn XDCI_POWER_ON() override {return kIOReturnUnsupported;}
#endif
    IOReturn XDCI_POWER_OFF() override {hook227(18);return kIOReturnUnsupported;}
#ifdef HES_PARAM228
    // Read-only snapshot for the size-checked 26C5035r AppleUSBXDCI layout.
    void snapshot228(unsigned shift) const {
        static_assert(sizeof(AppleUSBXDCI)==0x2650);
        auto bytes=reinterpret_cast<const unsigned char*>(this);
        uint32_t a,b;uint64_t m,n;
        __builtin_memcpy(&a,bytes+0x2628,4);
        __builtin_memcpy(&b,bytes+0x2638,4);
        __builtin_memcpy(&m,bytes+0x448,8);
        __builtin_memcpy(&n,bytes+0x450,8);
        unsigned v=(a>63?63:a)|((b>63?63:b)<<6)|(!!m<<12)|(!!n<<13)|0x4000u;
        extern unsigned param228;
        __atomic_fetch_or(&param228,v<<shift,__ATOMIC_RELEASE);
    }
#endif
#ifdef HES_PARAM229
    void configure229(unsigned available) {
        static_assert(sizeof(AppleUSBXDCI)==0x2650);
        if(!available || available>32)return;
        auto base=reinterpret_cast<unsigned char*>(this);
        uint32_t count,other;uint64_t m,n;
        __builtin_memcpy(&count,base+0x2628,4);
        __builtin_memcpy(&other,base+0x2638,4);
        __builtin_memcpy(&m,base+0x448,8);
        __builtin_memcpy(&n,base+0x450,8);
        if(count || other || m || n)return;
        count=1; // One verified level IRQ on this provider.
        __builtin_memcpy(base+0x2628,&count,4);
        hes_mark225(1u<<31);
    }
#endif
#ifdef HES_MAP230
    void bind230() {
        static_assert(sizeof(AppleUSBXDCI)==0x2650 && sizeof(void*)==8);
        auto base=reinterpret_cast<unsigned char*>(this);
        uint64_t a,b;
        __builtin_memcpy(&a,base+0x448,8);
        __builtin_memcpy(&b,base+0x450,8);
        if(a || b)return;
        auto p=getProvider();
        auto m=p?p->mapDeviceMemoryWithIndex(0,kIOMapInhibitCache):nullptr;
        if(!m)return;
        auto va=m->getVirtualAddress();
        if(m->getLength()!=0x1000 || m->getPhysicalAddress()!=0x0a60c000 ||
           !va || (va&4095) || !hes216::powered(reinterpret_cast<volatile const uint32_t*>(va))){
            m->release();
            return;
        }
        // Transfer the retained map to the 26C5035r XDCI cleanup path.
        __builtin_memcpy(base+0x448,&m,8);
        __builtin_memcpy(base+0x450,&va,8);
    }
#endif
    void XDCI_PARAMETERS() override {
        hook227(19);
#ifdef HES_PARAM228
        if((hes_native225()&3)==1)snapshot228(0);
#ifdef HES_PARAM229
        if((hes_native225()&3)==1)configure229((hes_native225()>>25)&63u);
#ifdef HES_MAP230
        if((hes_native225()&0x80000003u)==0x80000001u)bind230();
#endif
#endif
#endif
    }
    uint32_t XDCI_PERIODIC_USAGE() override {hook227(20);return 0;}
    void XDCI_PERIODIC_SET(uint32_t) override {hook227(21);}
#ifdef HES_XDCI217
    bool start(IOService *provider) override {
        result217=25;
        if(!provider || provider!=getProvider())return false;
#ifndef HES_NATIVE225
        if(!IOService::start(provider))return false;
#endif
        result217=26;
        auto map=provider->mapDeviceMemoryWithIndex(0,kIOMapInhibitCache);
        if(!map)return false;
        result217=27;
        if(map->getLength()>=457*sizeof(uint32_t))
            result217=hes216::prepare(reinterpret_cast<volatile const uint32_t *>(map->getVirtualAddress()));
#ifdef HES_PARAM229
        if(result217==47 && map->getVirtualAddress()){
            auto regs=reinterpret_cast<volatile const uint32_t *>(map->getVirtualAddress());
            auto hw=regs[0x144/4];
            if(hw!=~0u)hes_mark225(((hw>>15)&63u)<<25);
        }
#endif
        map->release();
#ifdef HES_XDCI218
        if((result217&47)!=47)return false;
        int type=0;
        unsigned flags=(result217&16)?8:0;
        if(XDCI_POWER_ON()==kIOReturnSuccess)flags|=1;
        if(provider->getWorkLoop())flags|=2;
        auto rc=provider->getInterruptType(0,&type);
        if(rc==kIOReturnSuccess && (type&kIOInterruptTypeLevel))flags|=4;
#ifdef HES_XDCI219
        unsigned payload=rc==kIOReturnSuccess?(unsigned(type)&4095u):(4096u|(unsigned(rc)&4095u));
        if(provider->getProperty("IOInterruptControllers"))payload|=8192;
        if(provider->getProperty("IOInterruptSpecifiers"))payload|=16384;
        flags|=payload<<8;
#endif
        result217=flags;
#ifdef HES_NATIVE225
        if((flags&15)!=7 || (payload&0x6000)!=0x6000)return false;
        hes_mark225(1);
#ifdef HES_PHASE243
        hes_checkpoint243(7);
#endif
        bool started=AppleUSBXDCI::start(provider);
#ifdef HES_PHASE243
        hes_checkpoint243(14);
#endif
#ifdef HES_PARAM228
        snapshot228(16);
#endif
        hes_mark225(started?6:2);
        return started;
#else
        return (flags&7)==7;
#endif
#else
        return (result217&47)==47;
#endif
    }
#else
    bool start(IOService *) override {return false;}
#endif
};
OSDefineMetaClassAndStructors(QcomDwc3Xdci,AppleUSBXDCI)

#ifdef HES_OVERRIDE235
static unsigned config235;
extern "C" unsigned hes_config235(){return config235;}
static unsigned classify235(IOService *child){
    auto obj=child->getProperty("ConfigurationType");
    if(!obj)return 0;
    auto value=OSDynamicCast(OSString,obj);
    if(!value)return 1;
    const char *names[]={"standardBringup","iBridgeBringup","ncmAuxBringup","ncmAuxOnlyBringup","ncmBringup","standard","default","none",""};
    for(unsigned i=0;i<9;++i)if(value->isEqualTo(names[i]))return i+2;
#ifdef HES_PHASE243
    if(value->isEqualTo("unknownHardware"))return 11;
#endif
    return 15;
}
static void select235(IOService *child,unsigned before){
    unsigned original=classify235(child);
    config235=0x800u|original;
    if(before==0 && child->metaCast("IOUSBDeviceController") && original!=2){
        config235|=16;
        if(child->setProperty("ConfigurationType","standardBringup"))config235|=32;
    }
    if(classify235(child)==2)config235|=64;
}
#endif
#ifdef HES_PUBLISH231
static unsigned report231;
extern "C" unsigned hes_report231(){return report231;}
static unsigned state231(IOService *child){
    auto s=child->getState();
    return ((s&kIOServiceRegisteredState)?1u:0u)|
           ((s&kIOServiceMatchedState)?2u:0u)|
           ((s&kIOServiceInactiveState)?4u:0u);
}
static void publish231(IOService *child,volatile const uint32_t *regs){
    unsigned before=state231(child);
#ifdef HES_OVERRIDE235
    select235(child,before);
#else
#ifdef HES_CONFIG234
    if(before==0 && child->metaCast("IOUSBDeviceController") && !child->getProperty("ConfigurationType"))
        child->setProperty("ConfigurationType","standardBringup");
#endif
#endif
    bool request=before==0;
    if(request)child->registerService();
    unsigned after=state231(child);
    report231=0xd1000000u|(before<<16)|(after<<19)|(unsigned(request)<<22);
    if(!regs || regs[72]!=0x33313130u)return;
    uint32_t ctl=regs[449],status=regs[451],events=regs[450],eps=regs[456];
    if(ctl==~0u || status==~0u || events==~0u || eps==~0u)return;
    report231|=0x800000u|(ctl>>31)|(((status>>22)&1)<<1)|
        ((eps&3)<<2)|((status&15)<<4)|((events&255)<<8);
}
#endif
#ifdef HES_PHASE243
// Only the no-reset frame has room for the pre-publication configuration.
// Keep select235's low seven bits and the state observed before select235.
extern "C" unsigned hes_config_sample243(){
    if(!(config235&0x800) || (report231>>24)!=0xd1)return 0;
    return 0x400u | (((report231>>16)&7u)<<7) | (config235&0x7fu);
}
#endif
#ifdef HES_DELAY232
#include <IOKit/IOLib.h>
#ifdef HES_CLIENT233
static unsigned clients233;
extern "C" unsigned hes_clients233(){return clients233;}
static void scan233(IOService *child,unsigned i){
    if(i==0)clients233=0xd3000000u;
    auto it=child->getClientIterator();
    if(!it)return;
    unsigned count=0,flags=0;
    while(auto obj=it->getNextObject()){
        auto client=OSDynamicCast(IOService,obj);
        if(!client)continue;
        if(count<3)++count;
        auto state=client->getState();
        if(!(state&kIOServiceInactiveState)){
            flags|=4;
            if(state&kIOServiceMatchedState)flags|=8;
        }
    }
    bool valid=it->isValid();
    it->release();
    if(valid)clients233|=(32u|count|flags|(child->isOpen()?16u:0u))<<(6*i);
}
#else
static inline void scan233(IOService *,unsigned){}
#endif
#ifdef HES_USABLE238
static unsigned request238(IOService *child,unsigned state,unsigned tag,unsigned clients){
    if(state!=3 || tag!=0xd4 || !(clients&32) || !(clients&8) ||
       !gIOPowerPlane || !child->inPlane(gIOPowerPlane))return 0;
    if(child->getPowerState()!=0)return 1;
#ifdef HES_PHASE243
    // D5 records eligibility even when the active request is suppressed.
    hes_checkpoint243(0x15);
#endif
#ifdef HES_SKIP_USABLE243
    return 0;
#else
    return child->makeUsable()==kIOReturnSuccess?2:3;
#endif
}
#endif
static unsigned history232;
extern "C" unsigned hes_history232(){return history232;}
static void observe232(IOService *child, volatile const uint32_t *regs){
    unsigned delays[]={0,100,900,2000};
    history232=0;
#ifdef HES_USABLE238
    unsigned request=0;
#endif
    for(unsigned i=0;i<4;++i){
#ifdef HES_PHASE243
        if(i==2)hes_checkpoint243(0x24);
#endif
        if(delays[i])IOSleep(delays[i]);
#ifdef HES_PHASE243
        if(i==2)hes_checkpoint243(0x1c);
#endif
        unsigned state=state231(child);
        scan233(child,i);
#ifdef HES_PHASE243
        if(i==2)hes_checkpoint243(0x1d);
#endif
#ifdef HES_CONFIG234
        auto config=OSDynamicCast(OSString,child->getProperty("ConfigurationType"));
        unsigned tag=!child->metaCast("IOUSBDeviceController")?0xd6u:
                     !config?0xd5u:config->isEqualTo("standardBringup")?0xd4u:0xd7u;
#ifdef HES_USABLE238
#ifdef HES_PHASE243
        if(i==1){
            hes_phase243(4);
            // Capture eligibility before the power request can schedule work.
            hes_live243(1,((tag&3)<<12)|(state<<8)|((clients233>>6)&63));
        }
#endif
        if(i==1)request=request238(child,state,tag,(clients233>>6)&63);
#ifdef HES_PHASE243
        if(i==1){
            hes_checkpoint243(request==2?0x16:request==3?0x17:0x18);
            hes_phase243(5);
        }
        if(i==2)hes_phase243(6);
#endif
        clients233=(clients233&0xffffffu)|((0xe0u|(request<<2)|(tag&3))<<24);
#else
        clients233=(clients233&0xffffffu)|(tag<<24);
#endif
#ifdef HES_OVERRIDE235
        if(tag==0xd4u)config235|=128u<<i;
#endif
#endif
#ifdef HES_PHASE243
        if(i==2)hes_checkpoint243(0x1e);
#endif
        unsigned sample=state;
        if(!(state&4) && regs && regs[72]==0x33313130u){
#ifdef HES_PHASE243
            unsigned ticket=i>=2?resetTime243.ticket():0;
            uint64_t now=ticket?counter243():0;
#endif
            auto ctl=regs[449],status=regs[451],eps=regs[456];
#ifdef HES_PHASE243
            resetTime243.sample(ticket,i,now,ctl);
#endif
            if(ctl!=~0u && status!=~0u && eps!=~0u)
                sample|=128u|((ctl>>31)<<3)|(((status>>22)&1)<<4)|((eps&3)<<5);
        }
        history232|=sample<<(8*i);
#ifdef HES_PHASE243
        if(i==1)hes_checkpoint243(0x1b);
        // CE reserves live cells D/E/F for synchronous command observations.
        (void)request;
#endif
    }
}
#endif
extern "C" unsigned hes_attach_xdci(IOService *nub){
    const OSSymbol *name=OSSymbol::withCString("AppleUSBXDCI");
    if(!name)return 9;
    auto base=OSMetaClass::getMetaClassWithName(name);
    name->release();
    if(!base || base->getClassSize()!=sizeof(AppleUSBXDCI))return 9;
    void *handle=OSMetaClass::preModLoad(g_kernel_kmod_info.name);
    if(!handle)return 10;
    hes_xdci_init();
    if(OSMetaClass::postModLoad(handle))return 10;
    auto child=OSTypeAlloc(QcomDwc3Xdci);
    if(!child)return 11;
    if(!child->init()){child->release();return 12;}
    if(!child->attach(nub)){child->release();return 13;}
    IOMemoryMap *map=nub->mapDeviceMemoryWithIndex(0,kIOMapInhibitCache);
    bool ok=false;
    if(map){
        auto regs=reinterpret_cast<volatile const uint32_t *>(map->getVirtualAddress());
        ok=child->getProvider()==nub && regs && map->getLength()>=0x124 && regs[72]==0x33313130u;
        map->release();
    }
    if(!ok){child->detach(nub);child->release();return 14;}
#ifdef HES_XDCI217
#ifdef HES_PUBLISH231
#ifdef HES_PHASE243
    hes_checkpoint243(6);
#endif
    if(child->start(nub)){
#ifdef HES_PHASE243
        hes_phase243(1);
#endif
        auto window=nub->mapDeviceMemoryWithIndex(0,kIOMapInhibitCache);
#ifdef HES_PHASE243
        hes_phase243(2);
#endif
        publish231(child,window && window->getLength()==4096 && window->getPhysicalAddress()==0x0a60c000 ?
            reinterpret_cast<volatile const uint32_t*>(window->getVirtualAddress()):nullptr);
#ifdef HES_PHASE243
        hes_live243(0,hes_config_sample243()|(((report231>>19)&7)<<12));
#endif
#ifdef HES_DELAY232
#ifdef HES_PHASE243
        hes_phase243(3);
        // D4: stagger the observer relative to the independent 1 s wake.
        // Sample eligibility only after the delay, never cache it across sleep.
        IOSleep(1400);
#endif
        observe232(child,window && window->getLength()==4096 && window->getPhysicalAddress()==0x0a60c000 ?
            reinterpret_cast<volatile const uint32_t*>(window->getVirtualAddress()):nullptr);
#endif
#ifdef HES_TRANSPORT236
#ifdef HES_PHASE243
        hes_phase243(7);
#endif
        inspect236(child,0);
#ifdef HES_PM237
#ifdef HES_PHASE243
        hes_phase243(8);
#endif
        sample237(child,nub);
#endif
#endif
#ifdef HES_PHASE243
        hes_phase243(9);
#endif
        if(window)window->release();
    }
#else
    child->start(nub);
#endif
#endif
    // Keep the attached child alive for the registry snapshot and this diagnostic boot.
    child->release();
    return 15;
}
