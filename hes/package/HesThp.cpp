#include "HesThp.h"
#include "HesTouch.h"
extern "C" {
#include "GeniSpi.h"
}
extern "C" bool hes_thp_read(hes::ThpSession *s) {
    if(!s)return false;
    s->failure=hes::ThpSession::Setup;
    s->transferStatus=0;
    if(!s->spi || !s->spi->cur_speed_hz || s->spi->cur_speed_hz>10000000 ||
       s->spi->last_mode!=0 || s->spi->last_cs!=0 || (s->spi->cur_bpw && s->spi->cur_bpw!=8) ||
       !hes::readHeader(s->tx,s->frameBytes,s->frameAddress)) return false;
    s->transferStatus=s->exchange?s->exchange(s->tx,s->rx,s->frameBytes+8):
        geni_spi_transfer(s->spi,s->tx,s->rx,s->frameBytes+8,0);
    s->failure=s->transferStatus?hes::ThpSession::Transfer:hes::ThpSession::None;
    return !s->transferStatus;
}
extern "C" bool hes_thp_irq(hes::ThpSession *s) {
    using T=hes::ThpSession;
    if(!s)return false;
    if(!s->decode){s->failure=T::Setup;return false;}
    HesFinger pts[10]{};
    unsigned count=10;
    s->retryBytes=0;
    bool received=hes_thp_read(s);
    if(received && s->requiredBytes){
        unsigned length=s->requiredBytes(s->rx+8,s->frameBytes);
        if(length>s->frameBytes && length<=hes::maxFrame){
            // A missed IRQ can invalidate the last frame's size prediction.
            // Read a complete replacement once, never splice two snapshots.
            s->frameBytes=s->retryBytes=length;
            received=hes_thp_read(s);
        }
    }
    if(received){
        if(!s->decode(s->context,s->rx+8,s->frameBytes,pts,&count))s->failure=T::Decode;
        else if(!hes::valid(pts,count))s->failure=T::InvalidPoints;
        else if(!hes_touch_frame(pts,count)){s->failure=T::Publish;return false;}
        else return true;
    }
    hes_touch_cancel();
    return false;
}
