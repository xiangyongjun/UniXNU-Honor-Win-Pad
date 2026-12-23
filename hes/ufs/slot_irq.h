#pragma once
#include <stdint.h>
namespace hesufs {
extern "C" int armcpu_spi_attach(uint32_t,bool,void (*)(void *),void *,uint32_t *,uint64_t *);
extern "C" int armcpu_spi_claim(uint32_t,void *,bool);
extern "C" int armcpu_spi_mask(uint32_t,bool);

// One pinned instance per boot. ArmCpu retains the target even if the
// readback fails. The IRQ never touches the HCI or takes the sleep lock.
class SlotIrq {
    enum Phase : unsigned { fresh, binding, ready, armed, queued, taken, failed };
    unsigned phase=fresh;
    void *target=nullptr;
    void (*enqueue)(void *)=nullptr;
    uint64_t id=0;
    bool move(Phase from,Phase to) {
        unsigned old=from;
        return __atomic_compare_exchange_n(&phase,&old,unsigned(to),false,
                                           __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
    }
    static void interrupt(void *arg) {
        auto &self=*static_cast<SlotIrq *>(arg);
        if(armcpu_spi_mask(intid,true) || !self.move(armed,queued)){
            self.invalidate();
            return;
        }
        self.enqueue(self.target);
    }
    void invalidate(){__atomic_store_n(&phase,unsigned(failed),__ATOMIC_RELEASE);}
public:
    static constexpr unsigned intid=297;
    SlotIrq()=default;
    SlotIrq(const SlotIrq &)=delete;
    SlotIrq &operator=(const SlotIrq &)=delete;
    // Call only after platform ownership verification with peripheral IE off.
    // enqueue must be IRQ safe and defer work to the owner thread.
    bool bind(void *cookie,void (*defer)(void *)){
        if(!cookie || !defer || !move(fresh,binding))return false;
        target=cookie;
        enqueue=defer;
        uint32_t config=0;
        if(!armcpu_spi_claim(intid,this,true)){invalidate();return false;}
        if(armcpu_spi_attach(intid,false,interrupt,this,&config,nullptr)){
            armcpu_spi_claim(intid,this,false);
            invalidate(); // Never mask another owner's line after bind failure.
            return false;
        }
        if((config&0xff07)!=0xa003 || !move(binding,ready)){
            invalidate();
            armcpu_spi_mask(intid,true);
            return false;
        }
        return true;
    }
    // Only one accepted registration and one request per pinned instance.
    // Request identity does not establish controller ownership.
    uint64_t arm(uint64_t token){
        if(!token || __atomic_load_n(&phase,__ATOMIC_ACQUIRE)!=ready)return 0;
        id=token;
        return move(ready,armed)?token:0;
    }
    // Owner lock required. Inspect and acknowledge the peripheral separately.
    uint64_t take(){return move(queued,taken)?id:0;}
    bool delivered(uint64_t token)const{
        return __atomic_load_n(&phase,__ATOMIC_ACQUIRE)==taken && token && token==id;
    }
    void cancel(){
        unsigned old=__atomic_exchange_n(&phase,unsigned(failed),__ATOMIC_ACQ_REL);
        if(old==ready || old==armed || old==queued || old==taken)armcpu_spi_mask(intid,true);
    }
};
}
