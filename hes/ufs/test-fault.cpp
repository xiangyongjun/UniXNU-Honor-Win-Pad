#include "fault.h"
#include <cassert>
using namespace hesufs;
static void (*handler)(void *);
static void *cookie;
static unsigned line, config = 3;
static int result;
extern "C" int armcpu_spi_attach(uint32_t id, bool edge, void (*fn)(void *), void *arg,
                                 uint32_t *readback, uint64_t *) {
    assert(!edge);
    line = id;
    handler = fn;
    cookie = arg;
    *readback = config;
    return result;
}
struct Bus {
    uint32_t status = 0x400, cleared = 0, terminated = 0;
    uint32_t faultStatus() { return status; }
    void clearFault(uint32_t mask) {
        cleared = mask;
        status &= ~mask;
    }
    void terminateStall() {
        assert(cleared & (1u << 30));
        terminated++;
    }
};
int main() {
    Bus b;
    FaultLine<Bus> f;
    assert(!f.bind(b, 81) && !line);
    assert(f.bind(b, 22) && line == 213 && !f.bind(b, 22));
    handler(cookie);
    assert(!f.fault() && !b.cleared && f.healthy());
    b.status = 0x40000402;
    handler(cookie);
    assert(!f.healthy() && b.terminated == 1 && b.status == 0x400 && f.fault() == 0x40000402);
    b.status = 0x408;
    handler(cookie);
    assert(f.fault() == 0x40000402 && b.cleared == 8);
    FaultLine<Bus> bad, failed, dirty;
    config = 7;
    assert(!bad.bind(b, 80) && line == 450);
    config = 3;
    result = -1;
    assert(!failed.bind(b, 0));
    b.status = 0x402;
    assert(!dirty.bind(b, 1) && line == 129);
}
