#pragma once
#include <IOKit/IOLocks.h>
#include "slot_wait.h"
namespace hesufs {
// Pinned for the lifetime of the controller. Owner supplies the IRQ drain.
struct XnuSlotWait {
    IOLock *lock;
    void *owner;
    bool (*drain)(void *,uint64_t,uint64_t);
    SlotScheduler scheduler();
};
}

#include <kern/thread_call.h>
namespace hesufs {
// One pinned deferred call. Prepare under the owner lock before registering
// the interrupt. The drain callback still needs a platform IRQ barrier.
class XnuSlotWorker {
    IOLock *lock=nullptr;
    thread_call_t call=nullptr;
    void *owner=nullptr;
    void (*service)(void *)=nullptr;
    unsigned phase=0;
    static void work(thread_call_param_t,thread_call_param_t);
public:
    XnuSlotWorker()=default;
    XnuSlotWorker(const XnuSlotWorker &)=delete;
    bool prepare(IOLock *,void *,void (*)(void *));
    static void scheduleSlot(void *);
    void cancelLocked();
    bool finishedLocked() const;
};
}
