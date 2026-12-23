#pragma once
#include "xnu_slot_wait.h"
namespace hesufs {
// Pinned together with the platform. The caller holds the same sleepable
// lock as the worker. A board IRQ barrier must not wait on this lock.
template<class Device> class XnuNop {
public:
    using Barrier=bool (*)(void *,uint64_t,uint64_t);
private:
    Device *device=nullptr;
    void *context=nullptr;
    Barrier barrier=nullptr;
    XnuSlotWorker worker;
    XnuSlotWait wait{};
    uint64_t completed=0;
    bool drained=false;
    static void dispatch(void *arg){
        auto &self=*static_cast<XnuNop *>(arg);
        auto &p=*self.device;
        const auto id=p.takeSlotInterrupt();
        if(!id || !p.slotCallback(id) || !p.slotReturned(id)){
            p.slotTimeout();
            return;
        }
        self.completed=id;
    }
    static bool drain(void *arg,uint64_t id,uint64_t end){
        auto &self=*static_cast<XnuNop *>(arg);
        if(!id || self.completed!=id || !self.worker.finishedLocked() || self.drained)
            return false;
        self.drained=self.barrier(self.context,id,end);
        return self.drained;
    }
public:
    XnuNop()=default;
    XnuNop(const XnuNop &)=delete;
    template<class Board,class Controller,class Inspect>
    bool runLocked(Device &p,Controller &host,Board board,IOLock *lock,
                   void *source,Inspect inspect,uint64_t epoch,void *irq,Barrier sync){
        if(device || !lock || !source || !inspect || !epoch || !irq || !sync ||
           board.worker || board.enqueue)return false;
        board.worker=&worker;
        board.enqueue=XnuSlotWorker::scheduleSlot;
        if(!board.complete() || !worker.prepare(lock,this,dispatch))return false;
        device=&p;
        context=irq;
        barrier=sync;
        wait={lock,this,drain};
        const bool ok=p.verifyNop(host,board,wait.scheduler(),source,inspect,epoch);
        worker.cancelLocked();
        return ok && drained && completed;
    }
};
}
