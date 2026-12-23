#pragma once
#include "platform.h"
#include "xnu_nop.h"
namespace hesufs {
// Lifetime matches the pinned device and its interrupt registration.
class XnuBootstrap {
    Platform *platform=nullptr;
    volatile uint32_t *dist=nullptr;
    XnuNop<Platform> nop;
public:
    bool runLocked(Platform &,Host &,BoardOps,IOLock *,void *,ControllerOwner::Inspect,
                   uint64_t,volatile uint32_t *);
};
}
