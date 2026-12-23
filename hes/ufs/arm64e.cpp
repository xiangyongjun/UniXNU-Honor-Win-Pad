// Compile-only instantiation. No driver registration or boot entry point.
#include "platform.h"
template bool hesufs::Host::start(hesufs::Backend<hesufs::Platform> &);
#include "usb152.h"
#include "../display/usb151.h"
hesufs::Usb152::Result eventTrial152(hesufs::Registry &registry, hesufs::Usb152::Handoff h) {
    return hesufs::Usb152::reserve(registry, h, [] {
        Event151 event;
        return event.trial<hesufs::XnuPages>();
    });
}
#include "leased158.h"
hesufs::Usb152::Result rootTrial158(hesufs::Leased158<hesufs::XnuPages> &trial,
    hesufs::Registry &r, hesufs::Usb152::Handoff h,
    bool (*check)(hesufs::Registry &,unsigned,unsigned,unsigned)) {
    if (!check) return hesufs::Usb152::denied;
    return trial.run(r,h,check);
}

#include "../usb/control160.h"
hesusb::Control160::Reply control160( hesusb::Control160 &c,const uint8_t *s,unsigned n,
    uint16_t vid,uint16_t pid,const Report154 *report){
    return c.setup(s,n,vid,pid,report);
}

#include "../usb/ep161.h"
#include "../usb/session161.h"
bool finish161(hesusb::Ep161 &ep,hesusb::Control160 &control,bool in,unsigned actual,bool &done){
    return ep.finish(control,in,actual,done);
}

#include "../usb/trb162.h"
bool arm162(hesusb::Trb162 &queue,hesusb::Trb162::Page &page,unsigned ep){
    return queue.arm(page,ep);
}
bool complete162(hesusb::Trb162 &queue,unsigned event,hesusb::Control160 &control,
                 bool &done,uint16_t vid,uint16_t pid,const Report154 *report){
    return queue.complete(event,control,done,vid,pid,report);
}

#include "../usb/ports163.h"
template bool hesusb::Command163::connect(hesusb::Ports163 &);
template bool hesusb::Command163::event(hesusb::Ports163 &,uint32_t,hesusb::Control160 &,bool &,bool);

#include "platform192.h"
hesufs::Usb152::Result inspect192(hesufs::Start152 &start, hesufs::Registry &owner,
    hesufs::Usb152::Handoff handoff, uintptr_t domain, uint64_t epoch,
    hesufs::Platform192::Held held, const uint64_t (&pages)[6]) {
    return hesufs::Platform192::inspect(start,owner,handoff,domain,epoch,held,pages);
}

#include "apps193.h"
auto checkUsb193=&hesufs::Apps193::usb;
auto checkUfs193=&hesufs::Apps193::ufs;

#include "link_trace.h"
hesufs::LinkTrace::State observeLink(hesufs::LinkTrace &trace, hesufs::LinkTrace::Sample sample) {
    return trace.observe(sample);
}
#include "link_handoff.h"
hesufs::LinkHandoff::Status checkLinkHandoff(hesufs::LinkHandoff &h,
    const hesufs::LinkHandoff::Capture &a, const hesufs::LinkHandoff::Capture &b,
    hesufs::LinkHandoff::Owner o) {
    return h.begin(a,b,o);
}

// Compile-only. Neither function is registered with a device.
bool compileBootstrapIrq(hesufs::Platform &p, void *worker, void (*enqueue)(void *)) {
    return p.bindBootstrapIrq(worker,enqueue);
}
uint64_t compileDeferredIrq(hesufs::Platform &p) {
    return p.takeSlotInterrupt();
}

bool compileVerifyNop(hesufs::Platform &p,hesufs::Host &host,const hesufs::BoardOps &ops,
                      hesufs::SlotScheduler scheduler,void *source,
                      hesufs::ControllerOwner::Inspect inspect,uint64_t generation){
    return p.verifyNop(host,ops,scheduler,source,inspect,generation);
}

#include "../usb/xdci_setup243.h"
template bool hesusb::XdciSetup243::prepare(const hesufs::Tables &,hesufs::Wired<hesufs::XnuPages> &,
    uintptr_t,uint8_t *,uint8_t *,hesusb::Trb162::Page &,const Descriptor &,Addresses &);
template bool hesusb::XdciSetup243::finish(unsigned,bool (*)(unsigned),Descriptor &,uint8_t (&)[8]);

#include "../usb/cb3_243.h"
using Bank243=hesusb::UsbBank243<hesusb::SetupPort243>;
using Session243=hesusb::SetupDomain243<hesufs::XnuPages>;
template class hesusb::UsbBank243<hesusb::SetupPort243>;
template bool Session243::start(Bank243 &,Descriptor &,Addresses &);
template bool Session243::finish(Bank243 &,unsigned,Descriptor &,uint8_t (&)[8]);
template bool Session243::stop(Bank243 &);
template class hesusb::SetupSession243<hesufs::XnuPages>;
