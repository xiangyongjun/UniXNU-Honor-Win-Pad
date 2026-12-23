#include "../usb/command163.h"
#include <cassert>
#include <initializer_list>
using namespace hesusb;

struct Stream {
    Trb162::Page transfer{};
    uint32_t words[10]={0x243};
    Report154 report{words,243};
    uint16_t vid=0x1209,pid=1;
    Control160 ctrl{};
    Command163 queue{true};
    bool done=false;
    unsigned dir=0;
    bool readCmd(unsigned d,uint32_t &v){v=d?0x10006:6;return true;}
    bool writeParam(unsigned,unsigned,uint32_t){return true;}
    bool writeCmd(unsigned d,uint32_t op){dir=d;return op==0x406;}
    void waitOneUs(){assert(false);}
    Stream(){
        ctrl.address=7;ctrl.config=1;
        assert(queue.connect(*this));
    }
    bool event(unsigned code){
        done=false;
        return queue.event(*this,code,ctrl,done,true);
    }
    bool finish(unsigned size=0,unsigned err=0){
        transfer.size=size;
        transfer.ctrl=transfer.ctrl&~1u;
        return event(0x40|(dir<<1)|err);
    }
    void setup(bool vendor=true){
        assert(!dir && transfer.ctrl==0xc23 && transfer.size==8);
        const uint8_t log[]={0xc0,0x5a,0x45,0x48,0,0,96,0};
        const uint8_t config[]={0x80,8,0,0,0,0,1,0};
        for(unsigned i=0;i<8;++i)transfer.bytes[i]=vendor?log[i]:config[i];
        assert(finish() && !done && dir && transfer.ctrl==0xc53);
        if(vendor)for(unsigned i=0;i<96;++i)assert(transfer.bytes[i]==uint8_t(report.text[i]));
    }
    void status(){
        assert(event(0x20c0) && !done && !dir && transfer.ctrl==0xc43);
    }
};

int main(){
    constexpr unsigned pending=2u<<28;
    Stream io;
    for(unsigned mode=0;mode<20000;++mode){
        io.setup();
        assert(io.finish(mode%3==0?0:pending|(mode%97)) && !io.done);
        io.status();
        assert(io.finish(mode%3==1?0:pending) && !io.done);
        assert(io.queue.superseded()==mode+1 && io.ctrl.config==1 && io.ctrl.address==7);
        io.setup();
        assert(io.finish() && !io.done);
        io.status();
        assert(io.finish() && io.done);
    }
    for(unsigned v:{1u,1u<<28,pending|97u,pending|0x01000000u,3u<<28}){
        Stream bad;bad.setup();
        assert(!bad.finish(v) && !bad.done && bad.queue.error==Command163::descriptor);
        assert(bad.queue.descriptorFault()==(v==1?Trb162::residual:Trb162::badStatus));
    }
    Stream other;other.setup(false);assert(!other.finish(pending) && !other.done);
    Stream setup;assert(!setup.finish(pending));
    Stream addr;addr.setup();addr.transfer.lo=0;
    assert(!addr.finish(pending) && addr.queue.descriptorFault()==Trb162::badAddress);
    Stream owner;owner.setup();assert(!owner.event(0x42) && owner.queue.descriptorFault()==Trb162::badOwner);
    Stream bus;bus.setup();assert(!bus.finish(pending,0x1000) && bus.queue.descriptorFault()==Trb162::badEvent);
    Stream limit;
    for(unsigned i=0;i<4;++i){
        limit.setup();assert(limit.finish(pending));limit.status();assert(limit.finish() && !limit.done);
    }
    limit.setup();assert(!limit.finish(pending) && limit.queue.descriptorFault()==Trb162::pendingLimit);
}
