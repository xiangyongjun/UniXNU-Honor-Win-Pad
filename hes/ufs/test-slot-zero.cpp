#include <initializer_list>
#include "slot_zero.h"
#include <cassert>
using namespace hesufs;
struct Model {
    SlotZero slot;
    unsigned regs[193]{},fences=0,rings=0,fault=0;
    Memory m{};
    Model(){
        m.pool[Transfer].iova=0x100001000ULL;
        m.pool[Task].iova=0x200002000ULL;
        regs[12]=0x10f;
        regs[9]=regs[13]=regs[24]=regs[32]=1;
        regs[20]=4096;regs[21]=1;regs[28]=8192;regs[29]=2;
    }
    bool exclusive(){return fault!=1;}
    bool noOutstanding(){return fault!=2;}
    bool linkAndPrivateIrqReady(){return fault!=3;}
    bool validMappings(const Memory &){return fault!=4;}
    unsigned read(unsigned off){return regs[off/4];}
    uint64_t slotCookie(){return fault==5?0:9;}
    void slotFence(){if(++fences==1 && fault==6)regs[21]=0;}
    void write(unsigned off,unsigned v){
        assert(fences==1 && !rings && off==0x58 && v==1);
        ++rings;
    }
    bool waitAndDrainSlot(uint64_t id,unsigned ms){
        assert(rings==1 && id==9 && ms==5000);
        if(fault==7)slot.expire();
        slot.interrupt(fault==8?8:id,fault==9?0x401:1,fault==10?1:0);
        if(fault!=11)slot.callback(id);
        if(fault!=12)slot.returned(id);
        if(fault==13)regs[8]=1;
        if(fault==14)regs[29]=0;
        return fault!=15;
    }
};
int main(){
    for(unsigned i=0;i<=15;i++){
        Model io;
        io.fault=i;
        auto e=io.slot.exchange(io,io.m);
        assert(e.decode(0x20,0,0).valid()==(i==0));
        assert(io.slot.exchange(io,io.m).busy);
        assert(io.rings==unsigned(!i || i>=7));
        assert((io.fences==2)==(i==0));
    }
    for(unsigned reg : {8u,9u,12u,13u,20u,21u,22u,24u,28u,29u,30u,32u,192u}){
        Model io;
        io.regs[reg]^=1;
        assert(io.slot.exchange(io,io.m).busy && !io.rings);
    }
}
