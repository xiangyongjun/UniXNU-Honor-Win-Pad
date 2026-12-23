#include <initializer_list>
#include "../package/HesGoodix.h"
#include "../package/HesTouchBoard.h"
#include <cassert>
#include <cstdio>
#include <cstring>
extern "C" {
#include "GeniSpi.h"
}
static uint8_t frame[8192];
static unsigned bytes,reported,cancels;
static unsigned transfers,failAt,growAt;
static unsigned versionReads,invalidVersions;
static int versionError;
static int versionExchange(const uint8_t *tx,uint8_t *rx,unsigned n){
    const uint8_t cmd[]={0xf1,0,1,0,0x14,255,255,255};
    assert(n==36 && !memcmp(cmd,tx,8));
    for(unsigned i=8;i<n;i++)assert(tx[i]==255);
    ++versionReads;
    memcpy(rx+8,frame,28);
    if(versionReads<=invalidVersions)rx[8+26]^=1;
    return versionError;
}
static int alternateExchange(const uint8_t *tx,uint8_t *rx,unsigned n){
    const uint8_t cmd[]={0xf1,0,1,4,0x74,255,255,255};
    assert(!memcmp(cmd,tx,8) && (n==40 || n==4104 || n==bytes+8));
    memcpy(rx+8,frame,n-8);
    return 0;
}
static HesFinger points[10];
static void put(unsigned i,unsigned v){frame[i]=v;frame[i+1]=v>>8;}
static void seal(){
    unsigned sum=0;
    for(unsigned i=0;i<14;i++)sum+=frame[i];
    put(14,sum);sum=0;
    for(unsigned i=0;i<bytes-4;i+=2)sum+=frame[i]+256u*frame[i+1];
    put(bytes-4,sum);put(bytes-2,sum>>16);
}
static void sample(unsigned x,unsigned y,int delta){
    for(unsigned j=0;j<2;j++)put(28+2*((x+j)*44+y),3000+delta);
}
static void begin(unsigned id=10){
    memset(frame,0,sizeof frame);
    bytes=32+2*hes::Goodix::cells;
    put(3,bytes);put(5,bytes);frame[10]=1;
    put(16,bytes-20);put(18,id);
    for(unsigned i=0;i<hes::Goodix::cells;i++)put(28+i*2,3000);
}
extern "C" int geni_spi_transfer(geni_spi *,const uint8_t *tx,uint8_t *rx,size_t n,int keep){
    const uint8_t cmd[]={0xf1,0,1,5,0x8c,255,255,255};
    assert(!keep && !memcmp(cmd,tx,8) && (n==40 || n==4508 || n==bytes+8));
    if(++transfers==failAt)return -7;
    if(transfers==growAt){put(3,bytes+2);seal();}
    memcpy(rx+8,frame,n-8);
    return 0;
}
extern "C" void hes_touch_cancel(){++cancels;reported=0;}
extern "C" bool hes_touch_frame(const HesFinger *p,unsigned n){
    assert(hes::valid(p,n));reported=n;memcpy(points,p,n*sizeof *p);return true;
}
int main(){
    for(unsigned fail:{0u,1u,2u,4u,6u}){
        const unsigned sequence[]={0,1800,7,3200,12,1,200};
        unsigned index=0;
        auto step=[&](unsigned v){
            assert(index<7 && sequence[index]==v);
            return ++index!=fail;
        };
        bool ok=hes::goodixPowerOn([&](bool high){return step(high);},
            [&](unsigned rail,unsigned mv){
                assert(rail==(mv==3200));
                return step(mv);
            },[&](unsigned ms){assert(step(ms));});
        assert(ok==!fail && index==(fail?fail:7));
    }
    static_assert(hes::spiPin(0)==0x44);
    static_assert(hes::spiPin(0x800)==0x1844);
    static_assert(hes::spiPin(0x1000)==0x1044);
    static_assert(hes::spiPin(0x80001fff)==0x80001c44);
    for(unsigned desktop:{4u,8u}){
        hes::TouchStart gate;
        for(unsigned i=0;i<600;++i){
            assert(!gate.ready(0x1000|desktop,i,true));
            assert(!gate.ready(0x2000|desktop,i,true));
            assert(!gate.ready(0x3003,i,true));
        }
        assert(!gate.armed);
        assert(!gate.ready(0x3003|desktop,17,true));
        assert(gate.armed && !gate.ready(0x3003|desktop,17,true));
        assert(!gate.ready(0xb003|desktop,18,true));
        assert(gate.ready(0x3003|desktop,18,true));
    }
    hes::TouchStart manual;
    for(unsigned i=0;i<150;++i)assert(!manual.ready(0x3003,0,false));
    assert(manual.ready(0x3003,0,false));
    geni_spi spi{};spi.cur_speed_hz=10000000;
    hes::Goodix g{};
    assert(g.configure(&spi));
    g.bus.exchange=versionExchange;
    assert(g.identify()==g.AllZero);
    memset(frame,255,28);
    assert(g.identify()==g.AllOnes);
    memset(frame,0,28);
    frame[0]=0x47;frame[6]=2;
    assert(g.identify()==g.BadChecksum && g.bus.frameAddress==0x1058c);
    put(26,0x49);
    unsigned attempts=0,sleeps=0;
    auto wait=[&](unsigned ms){assert(ms==350);++sleeps;};
    invalidVersions=5;versionReads=0;
    assert(g.detect(wait,attempts)==g.BadChecksum && attempts==5 && sleeps==4);
    assert(g.bus.frameAddress==0x1058c && g.bus.frameBytes==4500);
    invalidVersions=2;versionReads=sleeps=0;
    assert(g.detect(wait,attempts)==g.Alternate && attempts==3 && sleeps==2);
    assert(g.bus.frameAddress==0x10474 && g.bus.frameBytes==4096);
    versionError=-1;sleeps=0;
    assert(g.detect(wait,attempts)==g.NoTransfer && attempts==1 && !sleeps);
    assert(g.bus.frameAddress==0x10474 && g.bus.frameBytes==4096);
    versionError=0;
    g.bus.exchange=alternateExchange;
    begin();seal();
    assert(g.probe()==g.Changed && g.bus.frameBytes==bytes && g.headerStatus()==g.ValidHeader);
    assert(hes_goodix_irq(&g) && g.probe()==g.Unchanged);
    g.reset();
    assert(g.bus.frameAddress==0x10474 && g.bus.frameBytes==4096);
    assert(hes_goodix_irq(&g) && g.bus.frameBytes==bytes);
    memset(frame,0,32);
    assert(g.probe()==g.Invalid && g.headerStatus()==g.EmptyHeader);
    memset(frame,255,32);
    assert(g.probe()==g.Invalid && g.headerStatus()==g.HighHeader);
    put(3,21);
    assert(g.probe()==g.Invalid && g.headerStatus()==g.BadLength);
    put(3,22);
    assert(g.probe()==g.Invalid && g.headerStatus()==g.BadNext);
    put(5,22);
    assert(g.probe()==g.Invalid && g.headerStatus()==g.BadSum);
    memset(frame,0,28);
    frame[0]=0x47;frame[6]=1;put(26,0x48);
    g.bus.exchange=versionExchange;
    assert(g.identify()==g.Standard && g.bus.frameAddress==0x1058c && g.bus.frameBytes==4500);
    g.bus.exchange=nullptr;
    begin();seal();
    assert(g.probe()==g.Changed && g.bus.frameBytes==bytes);
    assert(hes_goodix_irq(&g) && !reported);
    assert(g.probe()==g.Unchanged && g.bus.frameBytes==bytes);
    frame[14]^=1;
    assert(g.probe()==g.Invalid && g.bus.frameBytes==bytes);
    spi.cur_speed_hz=0;
    assert(g.probe()==g.SpiError && g.bus.frameBytes==bytes);
    spi.cur_speed_hz=10000000;
    begin();put(3,8194);seal();assert(g.probe()==g.Invalid);
    assert(g.configure(&spi));
    auto send=[&](){seal();assert(hes_goodix_irq(&g));};
    for(unsigned id:{10u,11u}){
        begin(id);
        for(int i=0;i<8;i++){send();assert(!reported);}
        assert(g.bus.frameBytes==bytes);
        sample(16,21,900);send();assert(reported==1);
        unsigned first=points[0].id;
        assert(points[0].x==17*23040/28 && points[0].y==43*36864/88);
        sample(0,0,-900);send();assert(reported==2 && points[1].id==first && points[0].id!=first);
        sample(0,0,0);send();assert(reported==1 && points[0].id==first);
        sample(16,21,0);send();assert(!reported);
        sample(26,43,1000);send();assert(reported==1);
        frame[30]^=1;assert(!hes_goodix_irq(&g) && !reported && g.bus.frameBytes==4500);
        assert(g.lastDecode==g.BadBodySum);
    }
    assert(cancels==2);
    // A small control frame predicted 32 bytes but a matrix arrived instead.
    begin();seal();
    for(unsigned i=0;i<8;i++)send();
    sample(10,16,1200);seal();
    g.bus.frameBytes=32;transfers=0;
    assert(hes_goodix_irq(&g) && transfers==2 && reported==1 && g.warm()==8);
    assert(g.bus.retryBytes==bytes && g.bus.frameBytes==bytes);
    send();assert(transfers==3 && !g.bus.retryBytes);
    g.bus.frameBytes=32;transfers=0;frame[14]^=1;
    assert(!hes_goodix_irq(&g) && transfers==1 && !reported);
    assert(g.lastDecode==g.BadSum);
    seal();g.bus.frameBytes=32;transfers=0;failAt=2;
    assert(!hes_goodix_irq(&g) && transfers==2 && g.bus.failure==g.bus.Transfer && g.bus.transferStatus==-7);
    failAt=0;g.bus.frameBytes=32;transfers=0;growAt=2;
    assert(!hes_goodix_irq(&g) && transfers==2 && g.bus.failure==g.bus.Decode);
    assert(g.lastDecode==g.Truncated);
    growAt=0;
    begin();bytes=8192;put(3,bytes);put(5,bytes);seal();
    assert(hes_goodix_irq(&g) && g.bus.retryBytes==8192);
    g.reset();
    begin();seal();
    for(unsigned n=0;n<bytes;n++){unsigned cap=10;assert(!g.parse(frame,n,points,&cap));}
    put(16,65535);seal();assert(!hes_goodix_irq(&g) && g.lastDecode==g.BadBlock);
    begin();put(16,12);seal();assert(!hes_goodix_irq(&g) && g.lastDecode==g.ShortMatrix);
    begin();put(5,8193);seal();assert(!hes_goodix_irq(&g) && g.lastDecode==g.BadNext);
    begin();frame[10]=2;seal();assert(!hes_goodix_irq(&g) && g.lastDecode==g.BadBlock);
    begin();frame[10]=0;send();assert(!reported && g.lastDecode==g.ValidHeader);
    for(unsigned start=0;start<4;start++)for(unsigned axis:{1u,2u}){
        hes::Orientation o{};
        for(unsigned c:{start,start^axis,start^3u,start^axis^3u}){
            HesFinger finger={1,c&1?hes::maxX:0,c&2?hes::maxY:0};
            for(int r=0;r<6;++r)o.observe(&finger,1);
            o.observe(nullptr,0);
        }
        assert(o.done && o.swap==(axis==2));
        HesFinger tl={0,start&1?hes::maxX:0,start&2?hes::maxY:0};
        o.apply(tl);assert(!tl.x && !tl.y);
        unsigned tr=start^axis;
        HesFinger p={0,tr&1?hes::maxX:0,tr&2?hes::maxY:0};
        o.apply(p);assert(p.x==hes::maxX && !p.y);
    }
    g.autoSensitivity=true;g.reset();begin();
    for(int i=0;i<8;i++)send();
    assert(g.threshold==128);
    sample(10,16,75);send();assert(!reported);
    sample(10,16,300);send();assert(reported==1);
    // Stock HAL replay in goodix_stock.py selects the last complete
    // matrix. Exercise both orders and two distinct resting levels.
    auto pair=[&](unsigned last,bool pressed){
        begin(last);
        if(pressed)sample(10,16,900);
        unsigned block=bytes-20;
        memcpy(frame+16+block,frame+16,block);
        put(18,21-last);
        for(unsigned i=0;i<hes::Goodix::cells;i++){
            put(28+2*i,6000);
            if(last==11)put(28+block+2*i,(frame[28+block+2*i]+256u*frame[29+block+2*i])+1000);
        }
        bytes+=block;
        frame[10]=2;put(3,bytes);put(5,bytes);
    };
    g.reset();
    for(unsigned i=0;i<16;i++){
        pair(10+(i&1),false);
        seal();
        assert(g.probe()==g.Changed || g.bus.frameBytes==bytes);
        send();assert(!reported);
    }
    for(unsigned i=0;i<12;i++){
        pair(10+(i&1),true);send();
        assert(reported==1 && points[0].id==0 && points[0].x==11*23040/28);
    }
    pair(10,false);send();assert(!reported);
    put(16+12+2*hes::Goodix::cells,6);seal();assert(!hes_goodix_irq(&g) && !reported);
    g.reset();
    for(unsigned i=0;i<16;i++){begin(10+(i&1));send();assert(!reported);}
    for(unsigned i=0;i<8;i++){
        begin(10+(i&1));sample(3,3,700);send();
        assert(reported==1 && points[0].id==0);
    }
    g.reset();begin(11);send();assert(!reported);
    puts("Goodix mixed matrix order, independent calibration, slot continuity and short block rejection passed");
    assert(hes::sourceRate(0,0,0)==19200000 && hes::sourceRate(0x200,0,0)==0);
    assert(hes::sourceRate(0x101,0,0)==600000000);
    assert(hes::sourceRate(0x1601,1,~2u)==100000000);
    for(unsigned os:{1u,2u}){
        hes::SpiClock c{};
        c.consider(19200000,0,os);assert(c.actual==9600000);
        c.consider(600000000,1,os);assert(c.actual==10000000 && c.level==1);
    }
    puts("Goodix eight orientations, sensitivity and DFS clock passed");
    puts("THESCI1500 simulated SPI, both matrix types, IDs, release and bounds passed");
}
