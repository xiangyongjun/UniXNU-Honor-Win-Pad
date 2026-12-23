#include "HesPower.h"
#include "HesUcsi.h"
#include <IOKit/IOLib.h>
#include <IOKit/pwr_mgt/IOPMPowerSource.h>
#include <libkern/c++/OSNumber.h>
#include <libkern/c++/OSSymbol.h>
extern "C" {
#include "QcomGlink.h"
}
class HesBattery : public IOPMPowerSource {
    OSDeclareDefaultStructors(HesBattery)
    void number(const char *key,int value) {
        auto symbol=OSSymbol::withCString(key);
        auto n=OSNumber::withNumber((unsigned long long)(uint32_t)value,32);
        if(symbol && n) setPSProperty(symbol,n);
        OSSafeReleaseNULL(n); OSSafeReleaseNULL(symbol);
    }
public:
    void apply(const hes::Power &p) {
        setBatteryInstalled(true);
        setExternalConnected(p.online);
        setIsCharging(p.charging);
        setCurrentCapacity(p.pct); setMaxCapacity(100);
        setVoltage(p.mv); setCycleCount(p.cycles);
        number("Temperature",p.tempCenti);
        number("DesignCapacity",p.designMah); number("AppleRawMaxCapacity",p.fullMah);
        setProperty("FullyCharged",p.full);
        setProperty("HESUSBAdapterType",p.adapter,32);
        setProperty("HESUSBVoltageMV",p.usbMv,32);
        setProperty("HESUSBCurrentMA",p.usbMa,32);
        setProperty("HESUSBPD",p.pd); setProperty("HESUSBPPS",p.pps);
        setProperty("HESDataValid",true);
        updateStatus();
    }
};
OSDefineMetaClassAndStructors(HesBattery,IOPMPowerSource)
namespace {
struct BatteryLink {
    QcomGlink *bus;
    QcomGlinkChannel *ch;
    uint8_t storage[4096];
    hes::Connector port;
    bool monitor;
    uint64_t now;
    hes::Poll poll;
    hes::Units units;
    HesBattery *service;
    uint64_t next;
    bool up;
};
BatteryLink linkState{};
void state(void *arg,QcomGlinkChannel *,int up) {
    auto c=static_cast<BatteryLink *>(arg);
    c->port={}; c->up=up; c->poll={}; c->next=0;
    if(c->service) c->service->setProperty("HESDataValid",false);
}
void rx(void *arg,QcomGlinkChannel *,const uint8_t *data,uint32_t size) {
    auto c=static_cast<BatteryLink *>(arg);
    if(c->up && c->monitor) c->port.receive(data,size,c->now);
    if(c->up) c->poll.receive(data,size);
}
void publish(BatteryLink &c,const hes::Power &p) {
    if(c.service) {c.service->apply(p); return;}
    auto parent=IOService::getResourceService();
    auto s=new HesBattery;
    bool attached=false;
    if(!parent || !s || !s->init() || !(attached=s->attach(parent)) || !s->start(parent)) {
        if(attached) s->detach(parent);
        OSSafeReleaseNULL(s); return;
    }
    c.service=s;
    s->apply(p);
    s->registerService();
}
}
// Board GLINK owner serializes these calls and remains alive until shutdown.
// Attach only after confirming the firmware's raw BATTMGR units.
extern "C" bool hes_battery_attach(QcomGlink *bus,unsigned capDiv,unsigned tempMul) {
    auto &c=linkState;
    if(c.ch || !bus || (capDiv!=1 && capDiv!=100) || (tempMul!=1 && tempMul!=10)) return false;
    c.bus=bus; c.units={capDiv,tempMul};
    QcomGlinkClient client={state,rx};
    c.ch=qcom_glink_channel(bus,"PMIC_RTR_SOCCP_APPS",1024,4,c.storage,&client,&c,0);
    return c.ch!=nullptr;
}
// Must be enabled only by the sole OS UCSI owner before polling starts.
extern "C" void hes_ucsi_monitor_enable() { linkState.monitor=true; }
extern "C" void hes_battery_poll(uint64_t ms) {
    auto &c=linkState;
    c.now=ms;
    if(!c.ch || !c.up) return;
    if(c.monitor) {
        c.port.tick(ms);
        if(c.port.length && qcom_glink_send(c.bus,c.ch,c.port.packet,c.port.length)==QcomGlinkOk)
            c.port.sent();
        if(c.service) {
            bool valid=c.port.valid(ms);
            c.service->setProperty("HESConnectorValid",valid);
            c.service->setProperty("HESConnectorPDSink",valid && c.port.pd());
        }
    }
    if(ms<c.next) return;
    c.poll.timeout(ms);
    if(c.poll.index==hes::Fields) {
        hes::Power p;
        if(hes::decode(c.poll.data,c.units,p)) publish(c,p);
        else if(c.service) c.service->setProperty("HESDataValid",false);
        c.poll={}; c.next=ms+5000; return;
    }
    uint32_t req[6];
    if(c.poll.request(req,ms) && qcom_glink_send(c.bus,c.ch,req,sizeof req)!=QcomGlinkOk) {
        c.poll.pending=false; c.next=ms+100;
    }
}
