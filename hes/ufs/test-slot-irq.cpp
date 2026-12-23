#include "slot_irq.h"
#include "slot_wait.h"
#include "slot_zero.h"
#include <cassert>
using namespace hesufs;
static unsigned mode,masked,posted;
static void (*fire)(void *);
static void *arg;
extern "C" int armcpu_spi_claim(uint32_t n,void *p,bool take){
    assert(n==297 && p && (take || mode==1));
    return 1;
}
extern "C" int armcpu_spi_attach(uint32_t id,bool edge,void (*fn)(void *),void *p,uint32_t *cfg,uint64_t *){
    assert(id==297 && !edge);
    if(mode==1)return -1;
    fire=fn;arg=p;
    *cfg=mode==2?0xa007:0xa003;
    if(mode==3)fire(arg);
    return 0;
}
extern "C" int armcpu_spi_mask(uint32_t id,bool mask){
    assert(id==297 && mask);
    ++masked;
    return mode==4?-1:0;
}
static void defer(void *p){assert(p==&posted);++posted;}
struct Pipeline {
    SlotIrq line;
    SlotWait wait;
    NopWindow slot;
    unsigned scenario=0,wakes=0;
    static Pipeline &get(void *p){return *static_cast<Pipeline *>(p);}
    void run(unsigned fault){
        scenario=fault;
        posted=0;
        assert(line.bind(&posted,defer));
        assert(wait.bind({this,
            [](void *)->uint64_t{return 77;},
            [](void *,unsigned ms)->uint64_t{return ms;},
            [](void *)->uint64_t{return 1;},
            [](void *ctx,void *,uint64_t){
                auto &p=get(ctx);
                fire(arg);
                assert(posted==1 && !p.wakes);
                if(p.scenario==1)p.line.cancel();
                auto id=p.line.take();
                bool accepted=id && p.scenario!=2 && p.slot.irq(id,p.scenario==3?0:1);
                if(accepted)accepted=p.slot.callback(id) && p.slot.finish(id);
                p.wait.signal(id,accepted);
                return true;
            },
            [](void *ctx,void *){++get(ctx).wakes;},
            [](void *ctx,uint64_t id,uint64_t){
                auto &p=get(ctx);
                if(p.scenario==4)fire(arg);
                return p.line.delivered(id);
            }}));
        auto id=line.arm(wait.arm());
        assert(id==77 && slot.arm(id) && slot.submit(id));
        bool ok=wait.wait(id,5000) && line.delivered(id);
        assert(wakes==1 && ok==(scenario==0));
        if(ok)assert(!slot.close().busy);
    }
};
int main(){
    for(unsigned i=0;i<5;i++){Pipeline p;p.run(i);}
    for(mode=0;mode<=8;++mode){
        SlotIrq line;
        posted=masked=0;
        assert(!line.arm(99) && !line.bind(nullptr,defer));
        bool ok=line.bind(&posted,defer);
        assert(!line.bind(&posted,defer));
        if(mode>=1 && mode<=3){
            assert(!ok && !line.arm(99) && !posted);
            assert((masked!=0)==(mode!=1));
            continue;
        }
        assert(ok && !line.arm(0));
        if(mode==5){fire(arg);assert(!line.arm(99) && !posted);continue;}
        assert(line.arm(99)==99 && !line.arm(100));
        if(mode==6)line.cancel();
        fire(arg);
        if(mode==7)fire(arg);
        if(mode==8)line.cancel();
        assert(posted==unsigned(mode!=4 && mode!=6));
        assert(line.take()==(mode==0?99u:0u));
        assert(line.delivered(99)==(mode==0));
        assert(!line.delivered(100) && !line.take());
        line.cancel();
        assert(!line.delivered(99));
    }
}
