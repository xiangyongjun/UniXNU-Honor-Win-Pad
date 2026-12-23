#pragma once
#include "HesGpi.h"
extern "C" {
#include "GeniSpi.h"
}
namespace hes {
// Reuse the upstream QcomGeniSpi SE DMA transport (as in sheng), but pass
// IOVAs from our QUP1 context. The GPI rings must be deallocated first.
struct SeDma {
    bool enabled=false,halted=false;
    static void publish(void *,void *,size_t){__atomic_thread_fence(__ATOMIC_SEQ_CST);}
    static void consume(void *,void *,size_t){__atomic_thread_fence(__ATOMIC_ACQUIRE);}
    template<class IO> bool start(IO &io,geni_spi &spi,unsigned hz,unsigned level){
        if(enabled || halted || !io.data || !io.live() || io.engine.running ||
           io.engine.owned[0] || io.engine.owned[1] || io.engine.owned[2] ||
           (!io.seOnly() && !GpiSpi::free(io)) || !spi.se.rd || !spi.se.wr ||
           (spi.se.rd(spi.se.ctx,SE_GENI_STATUS)&GENI_STATUS_M_ACTIVE))return false;
        spi.use_dma=1;
        spi.poll_only=1;
        spi.dma.tx_virt=io.data+GpiSpi::tx;
        spi.dma.rx_virt=io.data+GpiSpi::rx;
        spi.dma.tx_phys=GpiSpi::addr+GpiSpi::tx;
        spi.dma.rx_phys=GpiSpi::addr+GpiSpi::rx;
        spi.dma.size=GpiSpi::maxBytes;
        spi.dma.clean=spi.dma.clean_inval=publish;
        spi.dma.inval=consume;
        if(geni_spi_init(&spi) || geni_spi_setup(&spi,0,0) ||
           geni_spi_set_clock(&spi,10000000,hz,level)){
            spi.use_dma=0;
            return false;
        }
        enabled=true;
        return true;
    }
    template<class IO> int transfer(IO &io,geni_spi &spi,const uint8_t *tx,uint8_t *rx,unsigned n){
        if(!enabled || halted || !spi.use_dma || !tx || !rx || !n || n>GpiSpi::maxBytes)
            return GENI_ERR_PARAM;
        // Do not start another transaction after ambiguous DMA completion.
        halted=true;
        if(!io.live() || io.engine.running)return GENI_ERR_IO;
        int rc=geni_spi_transfer(&spi,tx,rx,n,0);
        if(rc)return rc;
        if(!io.live() || spi.last_rx_in!=n || spi.last_tx_in!=n)return GENI_ERR_IO;
        halted=false;
        return 0;
    }
};
}
