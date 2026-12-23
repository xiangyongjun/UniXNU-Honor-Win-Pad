#include "../package/HesSeDma.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
using namespace hes;
// Execute the linked GeniSpi.c, mocking only the MMIO endpoints.
struct IO {
    alignas(4096) uint8_t pages[GpiSpace::bytes]{};
    uint8_t *data=pages;
    GpiSpi engine{};
    uint32_t se[4096]{};
    bool valid=true;
    unsigned fail=0,writes=0,frames=0;
    bool live(){return valid;}
    bool seOnly(){return fail==7;}
    unsigned read(unsigned r){assert(!seOnly());return r?0:(fail==1?1u<<20:0);}
    static unsigned get(void *ctx,unsigned r){
        assert(!(r&3) && r<0x4000);
        return static_cast<IO *>(ctx)->se[r/4];
    }
    static void put(void *ctx,unsigned r,unsigned value){
        auto &io=*static_cast<IO *>(ctx);
        assert(!(r&3) && r<0x4000);
        auto &regs=io.se;
        ++io.writes;
        regs[r/4]=value;
        if(r==SE_DMA_RX_IRQ_CLR)regs[SE_DMA_RX_IRQ_STAT/4]&=~value;
        if(r==SE_DMA_TX_IRQ_CLR)regs[SE_DMA_TX_IRQ_STAT/4]&=~value;
        if(r==SE_GENI_M_IRQ_CLEAR)regs[SE_GENI_M_IRQ_STATUS/4]&=~value;
        if(r!=SE_DMA_TX_LEN)return;
        ++io.frames;
        assert(!regs[SE_GSI_EVENT_EN/4] && !regs[SE_IRQ_EN/4]);
        assert(regs[SE_GENI_DMA_MODE_EN/4]&1);
        assert(regs[SE_DMA_RX_LEN/4]==value && value<=8200);
        assert(!regs[SE_DMA_TX_PTR_H/4] && !regs[SE_DMA_RX_PTR_H/4]);
        assert(regs[SE_DMA_TX_PTR_L/4]==0x40002000 && regs[SE_DMA_RX_PTR_L/4]==0x40005000);
        if(io.fail==2)return;
        memcpy(io.data+0x5000,io.data+0x2000,value);
        regs[SE_DMA_RX_LEN_IN/4]=value-(io.fail==3);
        regs[SE_DMA_TX_LEN_IN/4]=value-(io.fail==4);
        regs[SE_DMA_RX_IRQ_STAT/4]=io.fail==5?GENI_DMA_AHB_ERR:GENI_DMA_DONE;
        regs[SE_DMA_TX_IRQ_STAT/4]=GENI_DMA_DONE;
        if(io.fail==6)io.valid=false;
    }
};
int main(){
    for(unsigned fault=0;fault<=7;fault++){
        IO io;
        io.se[GENI_FW_REVISION_RO/4]=GENI_PROTO_SPI<<GENI_FW_PROTO_SHIFT;
        io.se[GENI_IF_DISABLE_RO/4]=1;
        io.se[SE_HW_PARAM_0/4]=(32u<<24)|(16u<<16);
        geni_spi s{};
        s.poll_limit=64;
        s.se={&io,IO::get,IO::put,[](void*,unsigned){}};
        s.wrapper={&io,[](void*,unsigned){return 0x40000000u;},nullptr,nullptr};
        SeDma dma;
        auto start=[&](){return dma.start(io,s,19200000,1);};
        io.engine.owned[2]=true;assert(!start());io.engine.owned[2]=false;
        io.engine.running=true;assert(!start());io.engine.running=false;
        io.valid=false;assert(!start());io.valid=true;
        io.se[SE_GENI_STATUS/4]=1;assert(!start());io.se[SE_GENI_STATUS/4]=0;
        io.fail=fault;assert(!io.writes);
        if(fault==1){assert(!start() && !io.writes);continue;}
        assert(start() && s.use_dma && s.cur_speed_hz==10000000);
        assert(io.se[GENI_SER_M_CLK_CFG/4]==((2u<<GENI_CLK_DIV_SHIFT)|GENI_SER_CLK_EN));
        uint8_t tx[8200]{},rx[8200]{};
        assert(dma.transfer(io,s,tx,rx,8201)==GENI_ERR_PARAM && !io.frames);
        for(unsigned n:{40u,4516u,8200u}){
            for(unsigned j=0;j<n;j++)tx[j]=uint8_t(j);
            int rc=dma.transfer(io,s,tx,rx,n);
            if(fault && fault!=7){
                assert(rc==(fault==2?GENI_ERR_TIMEOUT:GENI_ERR_IO) && dma.halted);
                assert(dma.transfer(io,s,tx,rx,n) && io.frames==1);
                break;
            }
            assert(!rc && !dma.halted && !memcmp(tx,rx,n));
        }
    }
    puts("Goodix SE DMA: idle-only handoff, both byte counts, transport and domain faults OK");
}
