#include "platform.h"
#include <cassert>
#include <cstdlib>
using namespace hesufs;
namespace hesufs {
extern "C" void *hesAlloc(size_t,size_t){abort();}
extern "C" void hesFree(void *,size_t){abort();}
extern "C" uintptr_t hesPhys(uintptr_t){abort();}
extern "C" int armcpu_spi_claim(uint32_t,void *,bool){__builtin_trap();}
extern "C" int armcpu_spi_attach(uint32_t,bool,void(*)(void*),void*,uint32_t*,uint64_t*){abort();}
extern "C" int armcpu_spi_mask(uint32_t,bool){abort();}
}
static bool unexpected(void*){abort();}
int main(){
    for(unsigned f=0;f<9;++f){
        alignas(4096) uint32_t hci[1024]{};
        hci[2]=0x400;hci[0]=0xd5c7031f;hci[12]=0x10f;
        hci[13]=hci[24]=1;hci[8]=0x400;
        Registry reg{};
        Tables tables;
        Platform p(hci,tables,reg);
        Host host;
        ControllerRecord r{uintptr_t(hci),uintptr_t(&p),1,true,true,true,0,0,0,0,0};
        auto reset=[](void*,bool)->bool{abort();};
        BoardOps ops{&p,reset,reset,[](void*,unsigned)->bool{abort();},unexpected,
            unexpected,[](void*,Stage)->bool{abort();},unexpected,unexpected,&p,[](void*){abort();}};
        SlotScheduler scheduler{&p,[](void*)->uint64_t{abort();},[](void*,unsigned)->uint64_t{abort();},
            [](void*)->uint64_t{abort();},[](void*,void*,uint64_t)->bool{abort();},
            [](void*,void*){abort();},[](void*,uint64_t,uint64_t)->bool{abort();}};
        switch(f){
        case 0:ops.waitUs=nullptr;break;
        case 1:scheduler.now=nullptr;break;
        case 2:r.firmwareReleased=false;break;
        case 3:r.exclusive=false;break;
        case 4:r.callbacks=1;break;
        case 5:hci[22]=1;break;
        case 6:hci[13]=0;break;
        case 7:r.generation=2;break;
        }
        auto inspect=[](void *ctx,ControllerRecord &v){v=*static_cast<ControllerRecord*>(ctx);return true;};
        assert(!p.verifyNop(host,ops,scheduler,&r,inspect,1));
        assert(host.stage==(f==8?Stage::Resources:Stage::Fresh));
        assert(!reg.owner && hci[24]==1 && hci[13]==unsigned(f!=6));
    }
}
