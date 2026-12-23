#pragma once
#include "aperture.h"
#include "controller.h"
#include "mapping.h"
namespace hesufs {
// Platform supplies the exclusive domain lease, interrupt and PHY primitives.
// Hold this object for the controller lifetime, including failed starts.
template <class Platform> class Backend : public Mapping<Platform> {
    Platform &p;
    Controller<Platform> controller;

  public:
    explicit Backend(Platform &bus) : Mapping<Platform>{bus}, p(bus), controller(bus) {}
    Domain acquire() {
        Domain d = p.acquireDomain();
        if (!d.ready() || !p.leaseWindow(d, Aperture::length()))
            return {};
        return d;
    }
    Snapshot snapshot() {
        return sample([&](unsigned off) { return p.read(off); });
    }
    bool checked(Stage s) {
        if (!p.exclusive())
            return false;
        switch (s) {
        case Stage::StopTransfer:
            return controller.stopTransfer();
        case Stage::StopHce:
            return controller.stopHce();
        case Stage::AssertReset:
            return p.resetDevice(true) && p.waitUs(10);
        case Stage::HostBcr:
            return p.irqDisabled() && p.resetHost(true) && p.waitUs(200) && p.resetHost(false) &&
                   p.waitUs(1000);
        case Stage::ReleaseReset:
            return p.phyPowered() && p.resetDevice(false) && p.waitUs(10);
        case Stage::Variant:
        case Stage::PhyMode:
        case Stage::QmpPower:
        case Stage::PrivateIrq:
        case Stage::CalibrateHce:
        case Stage::Link:
        case Stage::DeviceInit:
        case Stage::Descriptors:
        case Stage::RefClock:
            return p.platformStep(s);
        default:
            return false;
        }
    }
    bool publishStopped(const Memory &m) { return controller.publishStopped(m); }
    bool startAndVerifyBoth(const Memory &m) { return controller.startAndVerifyBoth(m); }
    Completion nop(const Memory &m) {
        return controller.bootstrapNop(m);
    }
};
} // namespace hesufs
