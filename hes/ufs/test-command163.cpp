#include "../usb/session161.h"
#include "../usb/command163.h"
#include <cassert>
using namespace hesusb;
struct Bus {
    alignas(4096) uint32_t ring[1024]{};
    Trb162::Page transfer{};
    uint32_t words[10]{0xa9};
    Report154 report{words,159};
    uint16_t vid=0x1234,pid=1;
    Command163 queue;
    unsigned mode=0,pos=0,params=0,commands=0,us=0,direction=0;
    bool pending=false,freed=false,retained=false;
    bool readCmd(unsigned d,uint32_t &v){
        if(!pending){v=mode==1?0x400:0;return true;}
        assert(direction==d);
        if(mode==2){v=0x406;return true;}
        pending=false;v=mode==3?0x11006:(mode==4 || (mode==10 && !d))?6:0x10006;return true;
    }
    bool writeParam(unsigned,unsigned i,uint32_t v){
        assert(i==params++ && v==(i==1?Trb162::bus:0));
        return !(mode==5 && i==1);
    }
    bool writeCmd(unsigned d,uint32_t cmd){
        assert(params==3 && cmd==0x406 && (transfer.ctrl&1));
        direction=d;params=0;pending=true;++commands;return true;
    }
    void waitOneUs(){++us;}
    bool owns(const volatile uint32_t *p){return p==ring && !(mode==5 && params==2);}
    unsigned count(){
        const unsigned trace[]={0x101,0x201,0x40,0x20c2,0x42,0x40,0x20c2,0x42,0x40,0x42,0x20c0,0x40};
        assert(pos<12);
        auto w=trace[pos];
        if(pos==3 && mode==6)w=0x20c0;
        if(pos==3 && mode==7)w=0x101;
        if(pos==3 && mode==8)return 0;
        if(w==0x40 || w==0x42){
            assert(direction==((w>>1)&1) && (transfer.ctrl&1));
            if(pos==2 || pos==5 || pos==8){
                uint8_t setup[][8]={{0,5,12},{0,9,1},{0xc0,0x5a,0x45,0x48,0,0,96}};
                for(unsigned i=0;i<8;i++)transfer.bytes[i]=setup[(pos-2)/3][i];
            }
            if(pos==9){
                assert(transfer.size==96);
                for(unsigned i=0;i<96;i++)assert(transfer.bytes[i]==uint8_t(report.text[i]));
            }
            transfer.size=mode==9 && pos==9?1:0;
            transfer.ctrl=transfer.ctrl&~1u;
        }
        ring[pos]=w;return 4;
    }
    bool ack(unsigned n){assert(n==4);++pos;return true;}
    void acquire(){}
    void releaseFence(){}
    void waitOneMs(){}
    bool connect(){return queue.connect(*this);}
    bool cancel(){return queue.cancel();}
    bool onEndpoint(unsigned w,Control160 &c,bool &done){return queue.event(*this,w,c,done);}
    bool halt(unsigned){return mode!=2;}
    bool detachAndSync(unsigned){return true;}
    void freeDetached(){freed=true;}
    void retain(){retained=true;}
};
int main(){
    for(unsigned i=0;i<11;i++){
        Bus io;io.mode=i;
        Session161 s;
        auto r=s.run(io,io.ring,15);
        using Q=Command163;
        Q::Error errors[]={Q::ok,Q::busy,Q::timeout,Q::rejected,Q::rejected,Q::ownership,
                           Q::sequence,Q::reset,Q::ok,Q::descriptor,Q::ok};
        assert(io.queue.error==errors[i] && io.freed!=io.retained);
        if(i==10)assert(io.queue.firstOut==6 && io.queue.lastCommand==6);
        if(i==4)assert(io.direction==1 && io.commands==2);
        if(!i || i==10)assert(r==Session161::delivered && io.commands==7 && io.pos==12);
        else if(i==2 || i==5)assert(r==Session161::lost && io.retained);
        else if(i==8)assert(r==Session161::timeout);
        else assert(r==Session161::transferError);
        if(i==2)assert(io.us==100 && io.commands==1);
    }
}
