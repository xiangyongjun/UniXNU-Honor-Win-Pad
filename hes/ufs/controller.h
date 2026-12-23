#pragma once
#include "host.h"

namespace hesufs {
// IO serializes operations against the ISR and owns the controller lease.
// waitClear must be bounded. No rollback to firmware lists after takeover.
template <class IO> class Controller {
    IO &io;
    enum Phase { Initial, TransferOff, Disabled, Published, Running, NopDone, Failed };
    Phase phase = Initial;
    uint64_t tr = 0, tm = 0;
    Snapshot snapshot() {
        return sample([&](unsigned off) { return io.read(off); });
    }
    bool idle(unsigned enabled) {
        auto r = snapshot();
        return io.exclusive() && r.ver == 0x400 && r.cap == 0xd5c7031f && r.hce == enabled &&
               !r.mcq && !r.tr && !r.tm && !r.tdb && !r.mdb && !r.ie && !(r.is & ~0x400u);
    }
    bool lists(unsigned transfer, unsigned task, uint32_t status) {
        auto r = snapshot();
        return io.exclusive() && io.noOutstanding() && r.ver == 0x400 && r.cap == 0xd5c7031f &&
               r.hce == 1 && r.hcs == status && (status == 0xf || status == 0x10f) && !r.mcq &&
               r.tr == transfer && r.tm == task && !r.tdb && !r.mdb;
    }
    bool bases() {
        return io.read(0x50) == uint32_t(tr) && io.read(0x54) == tr >> 32 &&
               io.read(0x70) == uint32_t(tm) && io.read(0x74) == tm >> 32;
    }
    // Read the inherited pair under the owner lock. Never use a previous
    // boot's addresses or infer ownership from a stable pair.
    bool inheritedLists() {
        tr = io.read(0x50);
        tr |= uint64_t(io.read(0x54)) << 32;
        tm = io.read(0x70);
        tm |= uint64_t(io.read(0x74)) << 32;
        if (!tr || !tm || tr == tm || ((tr | tm) & 1023) || ((tr | tm) >> 36))
            return false;
        return bases() && snapshot().inherited() && bases() &&
               io.exclusive() && io.noOutstanding();
    }
    bool same(const Memory &m) {
        return m.pool[Transfer].iova == tr && m.pool[Task].iova == tm && io.validMappings(m);
    }
    bool running(const Memory &m) {
        if (!io.exclusive() || !io.linkAndPrivateIrqReady() || !same(m))
            return false;
        const auto status = io.read(0x30);
        return bases() && lists(1, 1, status) && !(io.read(0x20) & 0x71884u) &&
               bases() && io.exclusive() && io.noOutstanding();
    }
    bool begin(Phase expected) {
        bool ok = phase == expected;
        phase = Failed;
        return ok && io.exclusive() && io.noOutstanding();
    }

  public:
    explicit Controller(IO &bus) : io(bus) {}
    Controller(const Controller &) = delete;
    // Bootstrap only. Consume the running phase even on timeout. No retry,
    // restoration or buffer release while DMA completion is uncertain.
    Completion bootstrapNop(const Memory &m) {
        if (!begin(Running) || !running(m) || !pristineLists(m))
            return {};
        const auto result = io.submitNop(m);
        if (!result.valid())
            return result;
        if (!running(m))
            return {};
        phase = NopDone;
        return result;
    }
    bool stopTransfer() {
        if (!begin(Initial) || !snapshot().inherited() || !inheritedLists())
            return false;
        io.write(0x60, 0);
        if (!io.waitClear(0x60, 1, 1000) || !idle(1) || !bases() || !io.noOutstanding())
            return false;
        phase = TransferOff;
        return true;
    }
    bool stopHce() {
        if (!begin(TransferOff) || !idle(1) || !bases() || !io.exclusive() || !io.noOutstanding())
            return false;
        io.write(0x34, 0);
        if (!io.waitClear(0x34, 1, 1000) || !idle(0))
            return false;
        phase = Disabled;
        return true;
    }
    bool publishStopped(const Memory &m) {
        if (!begin(Disabled) || !io.linkAndPrivateIrqReady())
            return false;
        const auto status = io.read(0x30);
        tr = m.pool[Transfer].iova;
        tm = m.pool[Task].iova;
        if (!tr || !tm || tr == tm || ((tr | tm) & 4095) || !same(m) || !lists(0, 0, status) ||
            !io.configureInterrupts() || !lists(0, 0, status))
            return false;
        io.write(0x50, uint32_t(tr));
        io.write(0x54, uint32_t(tr >> 32));
        io.write(0x70, uint32_t(tm));
        io.write(0x74, uint32_t(tm >> 32));
        if (!bases() || !lists(0, 0, status))
            return false;
        phase = Published;
        return true;
    }
    bool startAndVerifyBoth(const Memory &m) {
        if (!begin(Published) || !io.linkAndPrivateIrqReady())
            return false;
        const auto status = io.read(0x30);
        if (!same(m) || !bases() || !lists(0, 0, status))
            return false;
        io.write(0x80, 1);
        if (!lists(0, 1, status) || !bases() || !same(m))
            return false;
        io.write(0x60, 1);
        if (!lists(1, 1, status) || !bases())
            return false;
        phase = Running;
        return true;
    }
};
} // namespace hesufs
