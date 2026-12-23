#include "../package/HesThp.h"
#include <cassert>
#include <cstdio>
extern "C" {
#include "GeniSpi.h"
}
static unsigned sent,cancelled,callback;
static int fault,mode;
extern "C" int geni_spi_transfer(geni_spi *,const uint8_t *tx,uint8_t *rx,size_t bytes,int keep) {
    assert(!keep && bytes==8200 && tx[0]==0xf1 && tx[4]==0x78 && tx[7]==255);
    rx[8]=0xab;
    return fault;
}
extern "C" void hes_touch_cancel(){++cancelled;}
extern "C" bool hes_touch_frame(const HesFinger *p,unsigned n) {
    assert(n==1 && p[0].id==0 && p[0].x==42); ++sent; return mode!=3;
}
static bool decode(void *,const uint8_t *buf,unsigned n,HesFinger *p,unsigned *count) {
    assert(buf[0]==0xab && n==8192 && *count==10);
    *count=mode==2?11:1; p[0]={0,42,77}; return mode!=1;
}
int main(){
    geni_spi bus{};
    bus.cur_speed_hz=10000000;
    hes::ThpSession s{&bus,0x12345678,8192,nullptr,nullptr,{},{}};
    assert(!hes_thp_irq(&s));
    s.decode=decode;
    assert(hes_thp_irq(&s) && sent==1);
    fault=-1;
    assert(!hes_thp_irq(&s) && cancelled==1 && sent==1);
    assert(s.failure==s.Transfer && s.transferStatus==-1);
    fault=0;
    mode=1;assert(!hes_thp_irq(&s) && s.failure==s.Decode);
    mode=2;assert(!hes_thp_irq(&s) && s.failure==s.InvalidPoints);
    mode=3;assert(!hes_thp_irq(&s) && s.failure==s.Publish);
    mode=0;assert(hes_thp_irq(&s) && s.failure==s.None && !s.transferStatus);
    s.exchange=[](const uint8_t *tx,uint8_t *rx,unsigned n){
        ++callback;
        assert(n==8200 && tx[0]==0xf1 && tx[1]==0x12 && tx[4]==0x78 && tx[8199]==0xff);
        rx[8]=0xab;
        return fault;
    };
    assert(hes_thp_irq(&s) && callback==1 && s.failure==s.None);
    fault=-110;
    assert(!hes_thp_irq(&s) && callback==2 && s.failure==s.Transfer && s.transferStatus==-110);
    bus.cur_speed_hz=11000000;
    assert(!hes_thp_read(&s) && s.failure==s.Setup && callback==2);
    puts("HES THP mock GENI transfer and error release passed");
}
