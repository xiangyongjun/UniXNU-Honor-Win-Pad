#include "xnu_bootstrap.h"
#include <mach/mach_time.h>
namespace hesufs {
bool XnuBootstrap::runLocked(Platform &p,Host &host,BoardOps ops,IOLock *lock,
                             void *source,ControllerOwner::Inspect inspect,uint64_t epoch,
                             volatile uint32_t *distributor){
    if(platform || !distributor || (uintptr_t(distributor)&4095))return false;
    if(p.attempted || p.bootstrapDist || distributor==p.hci)return false;
    p.bootstrapDist=distributor;
    platform=&p;
    dist=distributor;
    return nop.runLocked(p,host,ops,lock,source,inspect,epoch,this,
        [](void *ctx,uint64_t id,uint64_t end){
            auto &self=*static_cast<XnuBootstrap *>(ctx);
            return self.platform->drainSlot(self.dist,id,end,[]()->uint64_t{return mach_absolute_time();});
        });
}
}
